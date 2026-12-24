#nullable enable

using System;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

namespace PolyGlue;

// Owns the source of a native stream, then the subscription that consumed it. Disposing it, or finalizing it when it was never disposed, releases the source or cancels and releases the subscription once.
internal sealed unsafe class PolyGlueStreamHandle : SafeHandle
{
    private const int Source = 0;
    private const int Subscribed = 1;
    private const int Consumed = 2;

    private int state = Source;

    private PolyGlueStreamHandle(PolyGlueToken* token) : base(0, true)
    {
        SetHandle((nint)token);
    }

    public override bool IsInvalid => handle == 0;

    // Takes over the source ticket a native call returned.
    internal static PolyGlueStreamHandle Adopt(ulong* words, int offset)
    {
        var token = PolyGlueOwner.Allocate();
        *token = *(PolyGlueToken*)(words + offset);
        return PolyGlueHold.Take(new PolyGlueStreamHandle(token));
    }

    // Consumes the source ticket whether or not the subscription succeeds, so a stream subscribes once.
    internal uint Subscribe()
    {
        if (state != Source)
        {
            return (uint)PolyGlueStatus.StaleHandle;
        }

        var token = Enter();

        try
        {
            var status = PolyGlueBridge.StreamSubscribe(token);
            state = status == (uint)PolyGlueStatus.Ok ? Subscribed : Consumed;
            return status;
        }
        finally
        {
            DangerousRelease();
        }
    }

    internal uint Request(ulong count)
    {
        var token = Enter();

        try
        {
            return PolyGlueBridge.StreamRequest(token, count);
        }
        finally
        {
            DangerousRelease();
        }
    }

    // Takes the next event and decodes its item while the event lives.
    // A failed end also hands over the details its producer published, which the caller releases.
    internal uint Take<T>(PolyGlueStreamTake take, PolyGlueStreamItem<T> item, out uint kind, out uint terminal, out nint details)
    {
        var receiver = GCHandle.Alloc(item);
        var token = Enter();
        uint takenKind = 0;
        uint takenTerminal = 0;
        nint takenDetails = 0;

        try
        {
            var status = take(token, GCHandle.ToIntPtr(receiver), &takenKind, &takenTerminal, &takenDetails);
            kind = takenKind;
            terminal = takenTerminal;
            details = takenDetails;
            return status;
        }
        finally
        {
            DangerousRelease();
            receiver.Free();
        }
    }

    // Completes when the subscription has an event or goes away. The notification may fire on any thread, before the watch returns too.
    internal Task Ready()
    {
        var wait = new PolyGlueStreamWait();
        var token = Enter();
        uint status;

        try
        {
            status = PolyGlueBridge.StreamWatch(token, wait.Key);
        }
        finally
        {
            DangerousRelease();
        }

        if (status != (uint)PolyGlueStatus.Ok)
        {
            wait.Abandon();
            throw PolyGlueException.From(status);
        }

        return wait.Task;
    }

    // Stops the producer early. A handle already released has nothing left to cancel.
    internal void Cancel()
    {
        if (state != Subscribed)
        {
            return;
        }

        try
        {
            var token = Enter();
            _ = PolyGlueBridge.StreamCancel(token);
            DangerousRelease();
        }
        catch (ObjectDisposedException)
        {
            return;
        }
    }

    protected override bool ReleaseHandle()
    {
        var token = (PolyGlueToken*)handle;
        var status = (uint)PolyGlueStatus.Ok;

        if (state == Subscribed)
        {
            _ = PolyGlueBridge.StreamCancel(token);
        }

        if (state != Consumed)
        {
            status = PolyGlueBridge.StreamRelease(token);
        }

        NativeMemory.Free(token);
        return status == (uint)PolyGlueStatus.Ok;
    }

    private PolyGlueToken* Enter()
    {
        var added = false;
        DangerousAddRef(ref added);
        return (PolyGlueToken*)handle;
    }
}
