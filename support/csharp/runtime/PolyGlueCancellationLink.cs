#nullable enable

using System;
using System.Runtime.InteropServices;
using System.Threading;

namespace PolyGlue;

// Links a .NET cancellation token to a native cancellation source, so cancelling the .NET token cancels the native token a call observes. A synchronous call keeps the link until it returns and an async call until its operation settles. Disposing the link releases the source and its token.
internal sealed unsafe class PolyGlueCancellationLink : IDisposable
{
    private readonly PolyGlueToken* source;
    private readonly PolyGlueToken* token;
    private readonly object gate = new();
    private readonly CancellationTokenRegistration registration;
    private bool disposed;

    internal PolyGlueCancellationLink(CancellationToken cancellationToken)
    {
        source = PolyGlueOwner.Allocate();
        token = PolyGlueOwner.Allocate();
        var status = PolyGlueBridge.CancelSourceCreate(source);

        if (status == (uint)PolyGlueStatus.Ok)
        {
            status = PolyGlueBridge.CancelSourceToken(source, token);

            if (status != (uint)PolyGlueStatus.Ok)
            {
                _ = PolyGlueBridge.CancelSourceRelease(source);
            }
        }

        if (status != (uint)PolyGlueStatus.Ok)
        {
            NativeMemory.Free(source);
            NativeMemory.Free(token);
            throw PolyGlueException.From(status);
        }

        registration = cancellationToken.Register(static state => ((PolyGlueCancellationLink)state!).Request(), this);
    }

    // Lends the native token to the call.
    internal void Write(ulong* words, int offset)
    {
        *(PolyGlueToken*)(words + offset) = *token;
    }

    public void Dispose()
    {
        // Disposing the registration waits for a running request, so the source is never released under it.
        registration.Dispose();

        lock (gate)
        {
            if (disposed)
            {
                return;
            }

            disposed = true;
        }

        _ = PolyGlueBridge.CancelTokenRelease(token);
        _ = PolyGlueBridge.CancelSourceRelease(source);
        NativeMemory.Free(token);
        NativeMemory.Free(source);
    }

    private void Request()
    {
        lock (gate)
        {
            if (!disposed)
            {
                _ = PolyGlueBridge.CancelSourceRequest(source);
            }
        }
    }
}
