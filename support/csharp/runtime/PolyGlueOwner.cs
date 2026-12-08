#nullable enable

using System;
using System.Runtime.InteropServices;

namespace PolyGlue;

// Owns one native reference to an implementation. Disposing it, or finalizing it when it was never disposed, releases the reference once.
internal sealed unsafe class PolyGlueOwner : SafeHandle
{
    private readonly bool owned;

    private PolyGlueOwner(PolyGlueToken* token, bool owned = true) : base(0, true)
    {
        this.owned = owned;
        SetHandle((nint)token);
    }

    public override bool IsInvalid => handle == 0;

    internal PolyGlueToken* Token => (PolyGlueToken*)handle;

    // Takes over a reference that native code handed out, such as the result of a call.
    internal static PolyGlueOwner Adopt(ulong* words, int offset)
    {
        var token = Allocate();
        *token = *(PolyGlueToken*)(words + offset);
        return new PolyGlueOwner(token);
    }

    // Uses a reference native code lends for one call, such as a scoped callback, without owning it. A use after the call fails with a typed status.
    internal static PolyGlueOwner Borrow(ulong* words, int offset)
    {
        var token = Allocate();
        *token = *(PolyGlueToken*)(words + offset);
        return new PolyGlueOwner(token, false);
    }

    // Keeps its own reference to one that native code only lent for a call.
    internal static PolyGlueOwner Retain(ulong* words, int offset)
    {
        var token = Allocate();
        var status = PolyGlueBridge.ProviderRetain((PolyGlueToken*)(words + offset), token);

        if (status != (uint)PolyGlueStatus.Ok)
        {
            NativeMemory.Free(token);
            throw PolyGlueException.From(status);
        }

        return new PolyGlueOwner(token);
    }

    // Retains another reference to the same implementation, under a lease so the source cannot be released meanwhile.
    internal PolyGlueOwner Retained()
    {
        var added = false;
        DangerousAddRef(ref added);

        try
        {
            return Retain((ulong*)Token, 0);
        }
        finally
        {
            if (added)
            {
                DangerousRelease();
            }
        }
    }

    internal void Write(ulong* words, int offset)
    {
        *(PolyGlueToken*)(words + offset) = *Token;
    }

    // Hands the reference to native code, which releases it, so this owner forgets it without releasing.
    internal void Transfer(ulong* words, int offset)
    {
        Write(words, offset);
        var token = handle;
        SetHandleAsInvalid();
        NativeMemory.Free((void*)token);
    }

    internal static PolyGlueToken* Allocate()
    {
        return (PolyGlueToken*)NativeMemory.AllocZeroed((nuint)sizeof(PolyGlueToken));
    }

    internal static PolyGlueOwner Take(PolyGlueToken* token)
    {
        return new PolyGlueOwner(token);
    }

    protected override bool ReleaseHandle()
    {
        var status = owned ? PolyGlueBridge.ProviderRelease((PolyGlueToken*)handle) : (uint)PolyGlueStatus.Ok;
        NativeMemory.Free((void*)handle);
        return status == (uint)PolyGlueStatus.Ok;
    }
}
