#nullable enable

using System;
using System.Collections.Generic;
using System.Threading;
using System.Threading.Tasks;

namespace PolyGlue.Internal;

// Sends the items of a C# stream to its reader in another language. It asks for the next item only when the reader wants one, without a thread of its own, and stops when the reader leaves.
internal sealed class StreamProducer<T>
{
    private const uint Capacity = 16;
    private readonly CancellationTokenSource storedCancellation = new();
    private readonly Token storedToken;
    private readonly Action<Writer, T> storedWrite;
    private readonly Signal storedCancelled;

    private StreamProducer(Token token, Action<Writer, T> write)
    {
        storedToken = token;
        storedWrite = write;
        storedCancelled = Signal.Cancelled(token, storedCancellation.Cancel);
    }

    // Starts to send and gives the source that the reader takes over.
    internal static unsafe Token Start(IAsyncEnumerable<T> items, Action<Writer, T> write)
    {
        Token producer = default;
        Token source = default;
        Failure.Require(Native.StreamCreate(Attachment.Context, Capacity, &producer, &source, null));

        try
        {
            _ = new StreamProducer<T>(producer, write).Send(items);
        }
        catch (Exception)
        {
            _ = Native.StreamRelease(producer, null);
            _ = Native.StreamRelease(source, null);
            throw;
        }

        return source;
    }

    private async Task Send(IAsyncEnumerable<T> items)
    {
        try
        {
            await using var iterator = items.GetAsyncEnumerator(storedCancellation.Token);

            while (await Wanted().ConfigureAwait(false) && await iterator.MoveNextAsync().ConfigureAwait(false))
            {
                while (!Offer(iterator.Current) && await Wanted().ConfigureAwait(false))
                {
                }
            }

            End();
        }
        catch (Exception error)
        {
            Failure.Publish(error, storedToken);
        }

        Release();
    }

    // Waits until the reader wants an item, or has left.
    private async Task<bool> Wanted()
    {
        await Ready().ConfigureAwait(false);
        return !storedCancelled.Fired;
    }

    private unsafe Task Ready()
    {
        return Signal.Ready(storedToken, &Native.StreamProducerWatch);
    }

    // Whether the stream took the item. It refuses one while it has no room.
    private unsafe bool Offer(T item)
    {
        var status = Writer.Send(item, Write, (block, size, failure) => Native.StreamOffer(storedToken, block, size, failure), out var details);

        if (status is PolyGlueStatus.NotReady or PolyGlueStatus.Cancelled)
        {
            Native.ErrorDestroy(details);
            return false;
        }

        Failure.Require(status, details);
        return true;
    }

    // An item that cannot cross is a failure of the producer and not of the reader.
    private void Write(Writer writer, T item)
    {
        try
        {
            storedWrite(writer, item);
        }
        catch (Exception error) when (error is not PolyGlueException { Status: PolyGlueStatus.ConversionFailed })
        {
            throw new PolyGlueException(PolyGlueStatus.ProviderFailed, (error as PolyGlueException)?.Explanation ?? error.Message);
        }
    }

    // A reader that left has already ended the stream.
    private unsafe void End()
    {
        _ = Native.StreamEnd(storedToken, PolyGlueStatus.Ok, null);
    }

    private unsafe void Release()
    {
        _ = Native.StreamRelease(storedToken, null);
    }
}
