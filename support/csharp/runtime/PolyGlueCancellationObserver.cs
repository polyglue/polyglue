#nullable enable

using System;
using System.Runtime.InteropServices;
using System.Threading;

namespace PolyGlue;

// Gives a C# implementation a .NET token that is cancelled when the native token native code lent it is cancelled. It observes until the call returns, and a token that was cancelled before the call is cancelled from the start.
internal sealed unsafe class PolyGlueCancellationObserver : PolyGlueReady, IDisposable
{
    private readonly CancellationTokenSource source = new();
    private readonly PolyGlueToken* observer;
    private bool disposed;

    internal PolyGlueCancellationObserver(ulong* words, int offset)
    {
        var lent = (PolyGlueToken*)(words + offset);
        var handle = GCHandle.ToIntPtr(GCHandle.Alloc(this));
        observer = PolyGlueOwner.Allocate();
        var status = PolyGlueBridge.CancelTokenSubscribe(lent, handle, observer);

        // A failed subscription never took the handle, so it is freed here. Otherwise native code frees it when the observer retires.
        if (status != (uint)PolyGlueStatus.Ok)
        {
            GCHandle.FromIntPtr(handle).Free();
            NativeMemory.Free(observer);
            throw PolyGlueException.From(status);
        }

        byte requested = 0;
        status = PolyGlueBridge.CancelTokenRequested(lent, &requested);

        if (status != (uint)PolyGlueStatus.Ok)
        {
            Dispose();
            throw PolyGlueException.From(status);
        }

        if (requested != 0)
        {
            source.Cancel();
        }
    }

    internal CancellationToken Token => source.Token;

    // The native token was cancelled.
    internal override void Run()
    {
        source.Cancel();
    }

    public void Dispose()
    {
        if (disposed)
        {
            return;
        }

        disposed = true;
        _ = PolyGlueBridge.CancelObserverRelease(observer);
        NativeMemory.Free(observer);
    }
}
