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
        var weak = Enter(storedHandle);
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

        var token = PolyGlueOwner.Allocate();
        var owner = Enter(held.Owner);
        uint status;

        try
        {
            status = PolyGlueBridge.WeakWeaken(owner, token);
        }
        finally
        {
            held.Owner.DangerousRelease();
        }

        return new PolyGlueWeakRef<T>(PolyGlueWeakHandle.Take(token, status), open);
    }

    // Takes over a weak ticket a native call returned. An empty ticket names no implementation.
    internal static PolyGlueWeakRef<T> Adopt(ulong* words, int offset, PolyGlueWeakOpen<T> open)
    {
        return new PolyGlueWeakRef<T>(Empty(words, offset) ? null : PolyGlueWeakHandle.Adopt(words, offset), open);
    }

    // Retains a weak ticket a native caller lent a C# implementation, so the implementation may keep it after its call.
    internal static PolyGlueWeakRef<T> Retain(ulong* words, int offset, PolyGlueWeakOpen<T> open)
    {
        if (Empty(words, offset))
        {
            return new PolyGlueWeakRef<T>(null, open);
        }

        var token = PolyGlueOwner.Allocate();
        return new PolyGlueWeakRef<T>(PolyGlueWeakHandle.Take(token, PolyGlueBridge.WeakRetain((PolyGlueToken*)(words + offset), token)), open);
    }

    // Inside a value, a C# implementation retains the weak ticket its caller lent, and a caller adopts the one a native call returned.
    internal static PolyGlueWeakRef<T> Decode(ulong* words, int offset, bool retain, PolyGlueWeakOpen<T> open)
    {
        return retain ? Retain(words, offset, open) : Adopt(words, offset, open);
    }

    // Hands native code a new weak ticket for the reference a C# implementation returns, which native code releases. An empty reference crosses as an empty ticket.
    internal static void Transfer(PolyGlueWeakRef<T> value, ulong* words, int offset)
    {
        ArgumentNullException.ThrowIfNull(value);

        if (value.storedHandle is null)
        {
            *(PolyGlueToken*)(words + offset) = default;
            return;
        }

        var weak = Enter(value.storedHandle);

        try
        {
            Check(PolyGlueBridge.WeakRetain(weak, (PolyGlueToken*)(words + offset)));
        }
        finally
        {
            value.storedHandle.DangerousRelease();
        }
    }

    // Inside a value, a caller lends its weak ticket through its call, and a C# implementation that has no call transfers a new one.
    internal static void Encode(PolyGlueWeakRef<T> value, PolyGlueCall? call, ulong* words, int offset)
    {
        if (call is null)
        {
            Transfer(value, words, offset);
            return;
        }

        Lend(value, call, words, offset);
    }

    // Lends the weak ticket for one call, which holds it until the call ends. An empty reference crosses as an empty ticket.
    internal static void Lend(PolyGlueWeakRef<T> value, PolyGlueCall call, ulong* words, int offset)
    {
        ArgumentNullException.ThrowIfNull(value);

        if (value.storedHandle is null)
        {
            *(PolyGlueToken*)(words + offset) = default;
            return;
        }

        *(PolyGlueToken*)(words + offset) = *call.Lease(value.storedHandle);
    }

    private static bool Empty(ulong* words, int offset)
    {
        return words[offset] == 0 && words[offset + 1] == 0 && words[offset + 2] == 0 && words[offset + 3] == 0;
    }

    // Leases the ticket until the caller releases it, so a concurrent Dispose cannot release it meanwhile. A disposed reference throws ObjectDisposedException.
    private static PolyGlueToken* Enter(PolyGlueWeakHandle handle)
    {
        var added = false;
        handle.DangerousAddRef(ref added);
        return handle.Token;
    }

    private static PolyGlueToken* Enter(PolyGlueOwner owner)
    {
        var added = false;
        owner.DangerousAddRef(ref added);
        return owner.Token;
    }

    private static void Check(uint status)
    {
        if (status != (uint)PolyGlueStatus.Ok)
        {
            throw PolyGlueException.From(status);
        }
    }
}
