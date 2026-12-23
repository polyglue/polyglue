#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue;

// Owns one native reference to shared bytes. Disposing it, or finalizing it when it was never disposed, releases the reference once. A borrowed handle names a loan that its native lender revokes, so it releases nothing.
internal sealed unsafe class PolyGlueDataHandle : PolyGlueReference
{
    private readonly bool storedBorrowed;

    private PolyGlueDataHandle(PolyGlueToken* token, bool borrowed = false) : base(token)
    {
        storedBorrowed = borrowed;
    }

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

    // Keeps its own reference to one that native code only lent.
    internal static PolyGlueDataHandle Retain(ulong* words, int offset)
    {
        var token = PolyGlueOwner.Allocate();
        return Take(token, PolyGlueBridge.DataRetain((PolyGlueToken*)(words + offset), token));
    }

    internal override PolyGlueDataHandle Retained()
    {
        var token = Enter();

        try
        {
            return Retain((ulong*)token, 0);
        }
        finally
        {
            DangerousRelease();
        }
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
