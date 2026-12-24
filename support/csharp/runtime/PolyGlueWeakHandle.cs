#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue;

// Owns one weak ticket. Disposing it, or finalizing it when it was never disposed, releases the ticket once without affecting the implementation it names.
internal sealed unsafe class PolyGlueWeakHandle : PolyGlueReference
{
    private PolyGlueWeakHandle(PolyGlueToken* token) : base(token)
    {
    }

    // Takes over a weak ticket that native code handed out, such as a returned WeakRef.
    internal static PolyGlueWeakHandle Adopt(ulong* words, int offset)
    {
        var token = PolyGlueOwner.Allocate();
        *token = *(PolyGlueToken*)(words + offset);
        return PolyGlueHold.Take(new PolyGlueWeakHandle(token));
    }

    // Keeps its own weak ticket for one that native code only lent.
    internal static PolyGlueWeakHandle Retain(ulong* words, int offset)
    {
        return PolyGlueHold.Take(Copy((PolyGlueToken*)(words + offset)));
    }

    private static PolyGlueWeakHandle Copy(PolyGlueToken* source)
    {
        var token = PolyGlueOwner.Allocate();
        return Take(token, PolyGlueBridge.WeakRetain(source, token));
    }

    internal override PolyGlueWeakHandle Retained()
    {
        var token = Enter();

        try
        {
            return Copy(token);
        }
        finally
        {
            DangerousRelease();
        }
    }

    // Owns the ticket a bridge function wrote into a token from Allocate, or frees the token and throws when the function failed.
    internal static PolyGlueWeakHandle Take(PolyGlueToken* token, uint status)
    {
        if (status != (uint)PolyGlueStatus.Ok)
        {
            NativeMemory.Free(token);
            throw PolyGlueException.From(status);
        }

        return new PolyGlueWeakHandle(token);
    }

    protected override bool ReleaseHandle()
    {
        var status = PolyGlueBridge.WeakRelease((PolyGlueToken*)handle);
        NativeMemory.Free((void*)handle);
        return status == (uint)PolyGlueStatus.Ok;
    }
}
