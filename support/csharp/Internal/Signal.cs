#nullable enable

using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;

namespace PolyGlue.Internal;

// Work that a notification of the runtime makes ready. It runs once on the thread pool, never inside the notification.
internal sealed unsafe class Signal
{
    private readonly Action storedWork;
    private readonly bool storedAlways;
    private volatile bool storedFired;

    private Signal(Action work, bool always)
    {
        storedWork = work;
        storedAlways = always;
    }

    // Set before the work is queued, so whoever wakes later already sees it.
    internal bool Fired => storedFired;

    // Arms a watch whose work also runs when its operation or stream goes away, because someone waits for it.
    internal static void Ready(Token ticket, delegate*<Token, Notification*, nint*, PolyGlueStatus> watch, Action work)
    {
        var signal = new Signal(work, true);
        var notification = signal.Arm();
        Require(watch(ticket, &notification, null), notification);
    }

    internal static Task Ready(Token ticket, delegate*<Token, Notification*, nint*, PolyGlueStatus> watch)
    {
        var ready = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
        Ready(ticket, watch, ready.SetResult);
        return ready.Task;
    }

    // Arms a watch of a cancellation, which can end without one.
    internal static Signal Cancelled(Completion completion, Action work)
    {
        var signal = new Signal(work, false);
        var notification = signal.Arm();
        Require(Native.AsyncOnCancel(completion, &notification, null), notification);
        return signal;
    }

    internal static Signal Cancelled(Token producer, Action work)
    {
        var signal = new Signal(work, false);
        var notification = signal.Arm();
        Require(Native.StreamProducerCancelWatch(producer, &notification, null), notification);
        return signal;
    }

    private Notification Arm()
    {
        return new Notification { Data = GCHandle.ToIntPtr(GCHandle.Alloc(this)), Notify = &Notify, Destroy = &Destroy };
    }

    // The runtime takes the notification only when the watch succeeds.
    private static void Require(PolyGlueStatus status, Notification notification)
    {
        if (status != PolyGlueStatus.Ok)
        {
            GCHandle.FromIntPtr(notification.Data).Free();
            throw Failure.Read(status);
        }
    }

    private void Fire()
    {
        if (storedFired)
        {
            return;
        }

        storedFired = true;
        ThreadPool.UnsafeQueueUserWorkItem(static work => work(), storedWork, false);
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void Notify(nint data)
    {
        ((Signal)GCHandle.FromIntPtr(data).Target!).Fire();
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void Destroy(nint data)
    {
        var handle = GCHandle.FromIntPtr(data);
        var signal = (Signal)handle.Target!;
        handle.Free();

        if (signal.storedAlways)
        {
            signal.Fire();
        }
    }
}
