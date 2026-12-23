#nullable enable

using System;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;

namespace PolyGlue;

// One async call into native code. Native code settles it once. Cancelling the token asks native code to cancel, and the task ends with the status the operation settles with.
internal sealed unsafe class PolyGlueOperation<T> : PolyGlueReady, PolyGlueReceiver
{
    private readonly TaskCompletionSource<T> completion = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private readonly PolyGlueDecoder<T> decoder;
    private readonly PolyGlueTake take;
    private readonly CancellationToken cancellationToken;
    private readonly object gate = new();
    private CancellationTokenRegistration registration;
    private nint handle;
    private bool settled;
    private T? result;
    private PolyGlueCancellationLink[] links = [];

    internal PolyGlueOperation(PolyGlueDecoder<T> decoder, PolyGlueTake take, CancellationToken cancellationToken)
    {
        this.decoder = decoder;
        this.take = take;
        this.cancellationToken = cancellationToken;
        Pending = PolyGlueOwner.Allocate();
    }

    internal PolyGlueToken* Pending { get; }

    internal Task<T> Task => completion.Task;

    public Exception? Failure { get; set; }

    // Keeps the cancellation links of the call's declared tokens until the operation settles, because native code may still observe them.
    internal void Keep(PolyGlueCancellationLink[] kept)
    {
        links = kept;
    }

    // Starts watching after native code accepted the start. A failure to watch releases the operation and reports its status.
    internal void Watch()
    {
        handle = GCHandle.ToIntPtr(GCHandle.Alloc(this));
        registration = cancellationToken.Register(static state => ((PolyGlueOperation<T>)state!).Cancel(), this);
        var status = PolyGlueBridge.AsyncWatch(Pending, handle);

        if (status != (uint)PolyGlueStatus.Ok)
        {
            registration.Dispose();
            GCHandle.FromIntPtr(handle).Free();
            _ = PolyGlueBridge.AsyncRelease(Pending);
            NativeMemory.Free(Pending);
            Unlink();
            throw PolyGlueException.From(status);
        }
    }

    // The start failed, so native code never created the operation. A token cancelled while the call was starting cancels the task, like one cancelled later.
    internal Task<T> Refuse(uint status)
    {
        NativeMemory.Free(Pending);

        if (status == (uint)PolyGlueStatus.Cancelled && cancellationToken.IsCancellationRequested)
        {
            return System.Threading.Tasks.Task.FromCanceled<T>(cancellationToken);
        }

        throw PolyGlueException.From(status);
    }

    internal override void Run()
    {
        nint details = 0;
        var status = take(Pending, handle, &details);
        var failure = Failure ?? PolyGlueException.From(status, details);

        lock (gate)
        {
            settled = true;
        }

        registration.Dispose();
        _ = PolyGlueBridge.AsyncRelease(Pending);
        NativeMemory.Free(Pending);
        GCHandle.FromIntPtr(handle).Free();
        Unlink();

        if (status == (uint)PolyGlueStatus.Ok)
        {
            completion.SetResult(result!);
            return;
        }

        if (Failure is null && status == (uint)PolyGlueStatus.Cancelled && cancellationToken.IsCancellationRequested)
        {
            completion.SetCanceled(cancellationToken);
            return;
        }

        completion.SetException(failure!);
    }

    public void Deliver(ulong* words, nint values)
    {
        result = decoder(words, values);
    }

    private void Unlink()
    {
        foreach (var link in links)
        {
            link.Dispose();
        }
    }

    private void Cancel()
    {
        lock (gate)
        {
            if (!settled)
            {
                _ = PolyGlueBridge.AsyncCancel(Pending);
            }
        }
    }
}
