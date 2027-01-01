#nullable enable

using System;
using System.Threading;
using System.Threading.Tasks;

namespace PolyGlue.Internal;

// The reading side of one stream.
internal sealed unsafe class Subscription : IDisposable
{
    private readonly Ticket storedTicket;

    internal Subscription(Ticket source)
    {
        Token subscription = default;
        var token = source.Enter();
        var status = Native.StreamSubscribe(token, &subscription, null);
        source.Exit();
        Failure.Require(status);
        storedTicket = new Ticket(subscription, TicketKind.Stream).Hold();
    }

    // Asks the producer for one more item.
    internal void Request(CancellationToken cancellationToken)
    {
        var token = storedTicket.Enter();
        var status = Native.StreamRequest(token, 1, null);
        storedTicket.Exit();
        Require(status, 0, cancellationToken);
    }

    // Whether there is an item or the stream ended, or null when neither is there yet.
    internal bool? Take<T>(Func<Reader, T> read, out T? item, CancellationToken cancellationToken)
    {
        byte present = 0;
        BytesView view = default;
        Token owner = default;
        nint details = 0;
        item = default;
        var status = Native.StreamTake(storedTicket.Enter(), &present, &view, (ulong)sizeof(BytesView), &owner, &details);
        storedTicket.Exit();

        if (status == PolyGlueStatus.NotReady)
        {
            Native.ErrorDestroy(details);
            return null;
        }

        Require(status, details, cancellationToken);

        if (present == 0)
        {
            return false;
        }

        try
        {
            item = read(new Reader(view));
            return true;
        }
        finally
        {
            _ = Native.ValueRelease(owner, null);
        }
    }

    // Completes when there is an item, the stream ended or the subscription went away.
    internal Task Ready()
    {
        var token = storedTicket.Enter();

        try
        {
            return Signal.Ready(token, &Native.StreamWatch);
        }
        finally
        {
            storedTicket.Exit();
        }
    }

    internal void Cancel()
    {
        try
        {
            _ = Native.StreamCancel(storedTicket.Enter(), null);
            storedTicket.Exit();
        }
        catch (ObjectDisposedException)
        {
            // The loop has already ended.
        }
    }

    public void Dispose()
    {
        Cancel();
        storedTicket.Dispose();
    }

    // The loop reports a cancellation that its own token asked for as such.
    private static void Require(PolyGlueStatus status, nint details, CancellationToken cancellationToken)
    {
        if (status == PolyGlueStatus.Ok)
        {
            return;
        }

        var failure = Failure.Read(status, details);
        cancellationToken.ThrowIfCancellationRequested();
        throw failure;
    }
}
