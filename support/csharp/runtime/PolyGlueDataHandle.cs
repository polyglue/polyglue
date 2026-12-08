#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue;

// Owns one native reference to shared bytes. Disposing it, or finalizing it when it was never disposed, releases the reference once. A borrowed handle names a loan that its native lender revokes, so it releases nothing.
internal sealed unsafe class PolyGlueDataHandle : SafeHandle
{
    private readonly bool storedBorrowed;

    private PolyGlueDataHandle(PolyGlueToken* token, bool borrowed = false) : base(0, true)
    {
        storedBorrowed = borrowed;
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

    // Names a loan for one call without owning it.
    internal static PolyGlueDataHandle Borrow(ulong* words, int offset)
    {
        var token = PolyGlueOwner.Allocate();
        *token = *(PolyGlueToken*)(words + offset);
        return new PolyGlueDataHandle(token, true);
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
        var status = storedBorrowed ? (uint)PolyGlueStatus.Ok : PolyGlueBridge.DataRelease((PolyGlueToken*)handle);
        NativeMemory.Free((void*)handle);
        return status == (uint)PolyGlueStatus.Ok;
    }
}
