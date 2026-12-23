#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue;

// Owns one native ticket: an implementation, shared bytes or a weak reference. Disposing it, or finalizing it when it was never disposed, releases the ticket once.
internal abstract unsafe class PolyGlueReference : SafeHandle
{
    protected PolyGlueReference(PolyGlueToken* token) : base(0, true)
    {
        SetHandle((nint)token);
    }

    public override bool IsInvalid => handle == 0;

    internal PolyGlueToken* Token => (PolyGlueToken*)handle;

    // Another ticket of its own for the same target.
    internal abstract PolyGlueReference Retained();

    // Leases the ticket until the caller calls DangerousRelease, so a concurrent dispose cannot release it meanwhile. A disposed reference throws ObjectDisposedException.
    internal PolyGlueToken* Enter()
    {
        var added = false;
        DangerousAddRef(ref added);
        return Token;
    }

    // Native code took the ticket over, so this reference frees its own storage without releasing the ticket.
    internal void Forget()
    {
        var token = handle;
        SetHandleAsInvalid();
        NativeMemory.Free((void*)token);
    }
}
