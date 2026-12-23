#nullable enable

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

namespace PolyGlue;

// Pumps the IAsyncEnumerable a C# implementation returned into a new native stream, whose source native code owns. The pump runs on .NET continuations without a thread of its own, asks for the next item only when the subscriber has demand, and stops when the subscriber cancels, which also cancels the token its iterator receives.
internal static class PolyGlueProducer<T>
{
    private const uint Window = 16;

    // Writes the source ticket that native code takes over, then starts the pump.
    internal static unsafe void Produce(IAsyncEnumerable<T> items, PolyGlueOffer<T> offer, ulong* words, int offset)
    {
        ArgumentNullException.ThrowIfNull(items);
        var producer = PolyGlueOwner.Allocate();
        PolyGlueToken source;
        var status = PolyGlueBridge.StreamCreate(Window, producer, &source);

        if (status != (uint)PolyGlueStatus.Ok)
        {
            NativeMemory.Free(producer);
            throw PolyGlueException.From(status);
        }

        *(PolyGlueToken*)(words + offset) = source;
        _ = Pump((nint)producer, items, offer);
    }

    // A cancelled subscriber already ended the stream, so only a producer that finished or failed ends it. A failure keeps the status of a PolyGlueException, and any other failure is a provider failure.
    private static async Task Pump(nint producer, IAsyncEnumerable<T> items, PolyGlueOffer<T> offer)
    {
        var status = PolyGlueStatus.Ok;
        string? failure = null;
        var stopped = false;

        try
        {
            var cancellation = Follow(producer);
            await using var iterator = items.GetAsyncEnumerator(cancellation.Token);

            while (true)
            {
                await Ready(producer).ConfigureAwait(false);

                // A reader that left wakes the producer too, and the iterator then runs no further.
                if (cancellation.Requested)
                {
                    stopped = true;
                    break;
                }

                if (!await iterator.MoveNextAsync().ConfigureAwait(false))
                {
                    break;
                }

                var offered = Offer(producer, offer, iterator.Current);

                while (offered == (uint)PolyGlueStatus.NotReady)
                {
                    await Ready(producer).ConfigureAwait(false);
                    offered = Offer(producer, offer, iterator.Current);
                }

                if (offered == (uint)PolyGlueStatus.Cancelled)
                {
                    stopped = true;
                    break;
                }

                if (offered != (uint)PolyGlueStatus.Ok)
                {
                    throw PolyGlueException.From(offered);
                }
            }
        }
        catch (OperationCanceledException)
        {
            status = PolyGlueStatus.Cancelled;
        }
        catch (PolyGlueException error)
        {
            status = error.ProviderStatus;
            failure = error.Explanation ?? error.Message;
        }
        catch (Exception error)
        {
            status = PolyGlueStatus.ProviderFailed;
            failure = error.Message;
        }
        finally
        {
            Finish(producer, stopped ? null : status, failure);
        }
    }

    private static unsafe PolyGlueProducerCancellation Follow(nint producer)
    {
        return new PolyGlueProducerCancellation((PolyGlueToken*)producer);
    }

    // Completes when the producer has demand or its subscriber goes away. The notification may fire on any thread, before the watch returns too.
    private static unsafe Task Ready(nint producer)
    {
        var wait = new PolyGlueStreamWait();
        var status = PolyGlueBridge.StreamProducerWatch((PolyGlueToken*)producer, wait.Key);

        if (status != (uint)PolyGlueStatus.Ok)
        {
            wait.Abandon();
            throw PolyGlueException.From(status);
        }

        return wait.Task;
    }

    // An item that cannot be encoded is a failure of the producer, not of the reader's arguments, and it keeps the reason.
    private static unsafe uint Offer(nint producer, PolyGlueOffer<T> offer, T item)
    {
        try
        {
            return offer((PolyGlueToken*)producer, item);
        }
        catch (PolyGlueException error) when (error.Status != PolyGlueStatus.ConversionFailed)
        {
            throw new PolyGlueException(PolyGlueStatus.ProviderFailed, error.Explanation ?? error.Message);
        }
    }

    // A failed producer passes the message of its exception to the reader.
    private static unsafe void Finish(nint producer, PolyGlueStatus? status, string? failure)
    {
        var token = (PolyGlueToken*)producer;

        if (status is { } failed && failure is not null)
        {
            var message = System.Text.Encoding.UTF8.GetBytes(failure);

            fixed (byte* bytes = message)
            {
                _ = PolyGlueBridge.StreamFail(token, (uint)failed, bytes, (nuint)message.Length);
            }
        }
        else if (status is { } ended)
        {
            _ = PolyGlueBridge.StreamEnd(token, (uint)ended);
        }

        _ = PolyGlueBridge.StreamRelease(token);
        NativeMemory.Free(token);
    }
}
