#nullable enable

using System;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;
using System.Threading;

namespace PolyGlue;

// Observes one service slot until it is disposed. The listener runs once when observation starts, so it can read the current state, and then after every set, clear and notify of the slot, on the thread that made the change.
public sealed unsafe class ServiceChanges : IDisposable
{
    private readonly Action listener;
    private readonly object gate = new();
    private PolyGlueToken* observation;

    internal ServiceChanges(Action listener)
    {
        this.listener = listener;
        Handle = GCHandle.ToIntPtr(GCHandle.Alloc(this));
        observation = PolyGlueOwner.Allocate();
    }

    internal nint Handle { get; }

    internal PolyGlueToken* Observation => observation;

    // Native code holds the handle once the observation is open and frees it after the last signal. A failed open never took it, so it is freed here.
    internal ServiceChanges Open(uint status)
    {
        if (status != (uint)PolyGlueStatus.Ok)
        {
            GCHandle.FromIntPtr(Handle).Free();
            NativeMemory.Free(observation);
            observation = null;
            throw PolyGlueException.From(status);
        }

        try
        {
            listener();
        }
        catch
        {
            Dispose();
            throw;
        }

        return this;
    }

    // A listener that throws during a change cannot report it to native code, so its exception is rethrown on the thread pool, where .NET handles it as unhandled.
    internal void Signal()
    {
        try
        {
            listener();
        }
        catch (Exception error)
        {
            ThreadPool.UnsafeQueueUserWorkItem(static failure => failure.Throw(), ExceptionDispatchInfo.Capture(error), false);
        }
    }

    // Stops the observation. A signal already running finishes first. A second call does nothing.
    public void Dispose()
    {
        PolyGlueToken* closing;

        lock (gate)
        {
            closing = observation;
            observation = null;
        }

        if (closing == null)
        {
            return;
        }

        var status = PolyGlueBridge.ServiceObservationClose(closing);
        NativeMemory.Free(closing);
        PolyGlueException.Check(status);
    }
}
