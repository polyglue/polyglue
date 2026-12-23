#nullable enable

using System;
using System.Collections.Generic;
using System.Threading;

namespace PolyGlue;

// A native stream that C# reads with await foreach. It owns the source until the enumeration subscribes, then the subscription, and it requests one item at a time, so the producer never runs ahead of the loop. Leaving the loop early cancels the producer, and Dispose releases a stream that is never read.
public sealed class PolyGlueStream<T> : IAsyncEnumerable<T>, IDisposable
{
    private const uint Item = 1;

    private readonly PolyGlueStreamHandle storedHandle;
    private readonly PolyGlueDecoder<T> decoder;
    private readonly PolyGlueStreamTake take;
    private int enumerated;

    private PolyGlueStream(PolyGlueStreamHandle handle, PolyGlueDecoder<T> decoder, PolyGlueStreamTake take)
    {
        storedHandle = handle;
        this.decoder = decoder;
        this.take = take;
    }

    // A stream is read once. A second enumeration throws PolyGlueException with StaleHandle.
    public IAsyncEnumerator<T> GetAsyncEnumerator(CancellationToken cancellationToken = default)
    {
        if (Interlocked.Exchange(ref enumerated, 1) != 0)
        {
            throw new PolyGlueException(PolyGlueStatus.StaleHandle);
        }

        return Read(cancellationToken);
    }

    // Releases the source or cancels the subscription now. Calling it again does nothing.
    public void Dispose()
    {
        storedHandle.Dispose();
    }

    // Adopts the source ticket a native call returned.
    internal static unsafe PolyGlueStream<T> Adopt(ulong* words, int offset, PolyGlueDecoder<T> decoder, PolyGlueStreamTake take)
    {
        return new PolyGlueStream<T>(PolyGlueStreamHandle.Adopt(words, offset), decoder, take);
    }

    // Cancelling the token cancels the subscription, so the producer stops and the loop throws OperationCanceledException.
    private async IAsyncEnumerator<T> Read(CancellationToken cancellationToken)
    {
        var item = new PolyGlueStreamItem<T>(decoder);

        try
        {
            Check(storedHandle.Subscribe(), cancellationToken);
            using var registration = cancellationToken.Register(static handle => ((PolyGlueStreamHandle)handle!).Cancel(), storedHandle);

            while (true)
            {
                Check(storedHandle.Request(1), cancellationToken);
                var status = storedHandle.Take(take, item, out var kind, out var terminal, out var details);

                while (status == (uint)PolyGlueStatus.NotReady)
                {
                    await storedHandle.Ready().ConfigureAwait(false);
                    status = storedHandle.Take(take, item, out kind, out terminal, out details);
                }

                if (item.Failure is not null)
                {
                    throw item.Failure;
                }

                Check(status, cancellationToken);

                if (kind == Item)
                {
                    yield return item.Item!;
                    continue;
                }

                Check(terminal, details, cancellationToken);
                yield break;
            }
        }
        finally
        {
            storedHandle.Dispose();
        }
    }

    // A failed end carries the message its producer published, and the details are released on every path.
    private static void Check(uint status, nint details, CancellationToken cancellationToken)
    {
        var failure = PolyGlueException.From(status, details);

        if (failure is null)
        {
            return;
        }

        cancellationToken.ThrowIfCancellationRequested();
        throw failure;
    }

    // A cancelled subscription fails its next request or ends with Cancelled, which the loop reports as the cancellation its token requested.
    private static void Check(uint status, CancellationToken cancellationToken)
    {
        if (status == (uint)PolyGlueStatus.Ok)
        {
            return;
        }

        cancellationToken.ThrowIfCancellationRequested();
        throw PolyGlueException.From(status);
    }
}
