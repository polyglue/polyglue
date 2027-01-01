#nullable enable

using System;
using System.Collections.Generic;
using System.Threading;

namespace PolyGlue.Internal;

// A stream of another language, which C# reads once with await foreach. It asks for one item at a time, so the producer never runs ahead of the loop, and leaving the loop stops the producer.
internal sealed class StreamReader<T>(Token source, Func<Reader, T> read) : IAsyncEnumerable<T>
{
    private readonly Ticket storedSource = new Ticket(source, TicketKind.Stream).Hold();
    private int storedReads;

    public IAsyncEnumerator<T> GetAsyncEnumerator(CancellationToken cancellationToken = default)
    {
        if (Interlocked.Exchange(ref storedReads, 1) != 0)
        {
            throw new PolyGlueException(PolyGlueStatus.StaleHandle, "A stream is read once");
        }

        return Read(cancellationToken);
    }

    private async IAsyncEnumerator<T> Read(CancellationToken cancellationToken)
    {
        using var subscription = Subscribe();
        using var cancellation = cancellationToken.UnsafeRegister(static state => ((Subscription)state!).Cancel(), subscription);

        while (true)
        {
            subscription.Request(cancellationToken);
            T? item;
            bool? present;

            while ((present = subscription.Take(read, out item, cancellationToken)) is null)
            {
                await subscription.Ready().ConfigureAwait(false);
            }

            if (present is false)
            {
                yield break;
            }

            yield return item!;
        }
    }

    // The source has no use left once it is read, whether or not the subscription succeeds.
    private Subscription Subscribe()
    {
        using (storedSource)
        {
            return new Subscription(storedSource);
        }
    }
}
