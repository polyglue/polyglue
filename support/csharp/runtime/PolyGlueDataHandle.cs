#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue;

// Owns one native reference to shared bytes. Disposing it, or finalizing it when it was never disposed, releases the reference once.
internal sealed unsafe class PolyGlueDataHandle : SafeHandle
{
    private PolyGlueDataHandle(PolyGlueToken* token) : base(0, true)
    {
        SetHandle((nint)token);
    }

    public override bool IsInvalid => handle == 0;

    internal PolyGlueToken* Token => (PolyGlueToken*)handle;

    // Takes over a reference that native code handed out, such as a returned DataRef.
    internal static PolyGlueDataHandle Adopt(ulong* words, int offset)
    {
        var token = PolyGlueOwner.Allocate();
        *token = *(PolyGlueToken*)(words + offset);
        return new PolyGlueDataHandle(token);
    }

    // Owns the reference a bridge function wrote into a token from Allocate, or frees the token and throws when the function failed.
    internal static PolyGlueDataHandle Take(PolyGlueToken* token, uint status)
    {
        if (status != (uint)PolyGlueStatus.Ok)
        {
            NativeMemory.Free(token);
            throw PolyGlueException.From(status);
        }

        return new PolyGlueDataHandle(token);
    }

    protected override bool ReleaseHandle()
    {
        var status = PolyGlueBridge.DataRelease((PolyGlueToken*)handle);
        NativeMemory.Free((void*)handle);
        return status == (uint)PolyGlueStatus.Ok;
    }
}
