#nullable enable

using System;

namespace PolyGlue;

// Names an implementation without keeping it alive. Lock returns the implementation while some owner still holds it, or null after its last owner has gone. The collector releases the weak ticket, and Dispose releases it at once without affecting the implementation.
public sealed unsafe class PolyGlueWeakRef<T> : IDisposable where T : class
{
    private readonly PolyGlueWeakHandle? storedHandle;
    private readonly PolyGlueWeakOpen<T> storedOpen;

    private PolyGlueWeakRef(PolyGlueWeakHandle? handle, PolyGlueWeakOpen<T> open)
    {
        storedHandle = handle;
        storedOpen = open;
    }

    // Whether this reference names no implementation at all.
    public bool IsEmpty => storedHandle is null;

    // The implementation while it lives, or null after its last owner has gone.
    public T? Lock()
    {
        if (storedHandle is null)
        {
            return null;
        }

        var owner = stackalloc ulong[4];
        uint present = 0;
        var weak = storedHandle.Enter();
        uint status;

        try
        {
            status = PolyGlueBridge.WeakUpgrade(weak, (PolyGlueToken*)owner, &present);
        }
        finally
        {
            storedHandle.DangerousRelease();
        }

        Check(status);
        return present == 0 ? null : storedOpen(owner, 0);
    }

    // Releases the weak ticket now instead of when the collector finalizes it. Calling it again does nothing, and the implementation is not affected.
    public void Dispose()
    {
        storedHandle?.Dispose();
    }

    // Only a reference that crosses as a native provider can be weakened. A C# implementation has no native owner, so it fails with InvalidArgument.
    internal static PolyGlueWeakRef<T> Weaken(T value, PolyGlueWeakOpen<T> open)
    {
        ArgumentNullException.ThrowIfNull(value);

        if (value is not PolyGlueHeld held)
        {
            throw PolyGlueException.From((uint)PolyGlueStatus.InvalidArgument);
        }

        var owner = held.Owner.Enter();
        var token = PolyGlueOwner.Allocate();
        uint status;

        try
        {
            status = PolyGlueBridge.WeakWeaken(owner, token);
        }
        finally
        {
            held.Owner.DangerousRelease();
        }

        return new PolyGlueWeakRef<T>(PolyGlueHold.Take(PolyGlueWeakHandle.Take(token, status)), open);
    }

    // Takes over a weak ticket a native call returned. An empty ticket names no implementation.
    internal static PolyGlueWeakRef<T> Adopt(ulong* words, int offset, PolyGlueWeakOpen<T> open)
    {
        return new PolyGlueWeakRef<T>(Empty(words, offset) ? null : PolyGlueWeakHandle.Adopt(words, offset), open);
    }

    // Retains a weak ticket that native code only lends while C# reads it, so C# may keep it.
    internal static PolyGlueWeakRef<T> Retain(ulong* words, int offset, PolyGlueWeakOpen<T> open)
    {
        return new PolyGlueWeakRef<T>(Empty(words, offset) ? null : PolyGlueWeakHandle.Retain(words, offset), open);
    }

    // Shares the weak ticket with native code: a call lends it until it ends, and the result of a C# implementation gives native code a ticket of its own. An empty reference crosses as an empty ticket.
    internal static void Encode(PolyGlueWeakRef<T> value, PolyGlueReferences references, ulong* words, int offset)
    {
        ArgumentNullException.ThrowIfNull(value);

        if (value.storedHandle is null)
        {
            *(PolyGlueToken*)(words + offset) = default;
            return;
        }

        references.Share(value.storedHandle, words, offset);
    }

    private static bool Empty(ulong* words, int offset)
    {
        return words[offset] == 0 && words[offset + 1] == 0 && words[offset + 2] == 0 && words[offset + 3] == 0;
    }

    private static void Check(uint status)
    {
        if (status != (uint)PolyGlueStatus.Ok)
        {
            throw PolyGlueException.From(status);
        }
    }
}
