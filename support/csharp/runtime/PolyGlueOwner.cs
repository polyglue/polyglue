#nullable enable

using System;
using System.Runtime.InteropServices;

namespace PolyGlue;

// Owns one native reference to an implementation. Disposing it, or finalizing it when it was never disposed, releases the reference once.
internal sealed unsafe class PolyGlueOwner : PolyGlueReference
{
    private readonly bool owned;

    private PolyGlueOwner(PolyGlueToken* token, bool owned = true) : base(token)
    {
        this.owned = owned;
    }

    // Takes over a reference that native code handed out, such as the result of a call.
    internal static PolyGlueOwner Adopt(ulong* words, int offset)
    {
        var token = Allocate();
        *token = *(PolyGlueToken*)(words + offset);
        return Keep(token);
    }

    // Uses a reference native code lends for one call, such as a scoped callback, without owning it. A use after the call fails with a typed status.
    internal static PolyGlueOwner Borrow(ulong* words, int offset)
    {
        var token = Allocate();
        *token = *(PolyGlueToken*)(words + offset);
        return PolyGlueHold.Take(new PolyGlueOwner(token, false));
    }

    // Keeps its own reference to one that native code only lent for a call.
    internal static PolyGlueOwner Retain(ulong* words, int offset)
    {
        return PolyGlueHold.Take(Copy((PolyGlueToken*)(words + offset)));
    }

    // Holds a reference a bridge function wrote into a token from Allocate, such as the handle of a service.
    internal static PolyGlueOwner Keep(PolyGlueToken* token)
    {
        return PolyGlueHold.Take(new PolyGlueOwner(token));
    }

    private static PolyGlueOwner Copy(PolyGlueToken* source)
    {
        var token = Allocate();
        var status = PolyGlueBridge.ProviderRetain(source, token);

        if (status != (uint)PolyGlueStatus.Ok)
        {
            NativeMemory.Free(token);
            throw PolyGlueException.From(status);
        }

        return new PolyGlueOwner(token);
    }

    internal override PolyGlueOwner Retained()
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

    internal static PolyGlueToken* Allocate()
    {
        return (PolyGlueToken*)NativeMemory.AllocZeroed((nuint)sizeof(PolyGlueToken));
    }

    // Owns a reference that goes on to native code, such as a new C# provider.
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
