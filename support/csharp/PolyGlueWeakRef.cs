#nullable enable

using System;
using PolyGlue.Internal;

namespace PolyGlue;

// Names an object without keeping it alive. Lock returns the object while some owner still holds it, or null after its last owner has gone. The collector releases the reference, and Dispose releases it at once without affecting the object.
public sealed unsafe class PolyGlueWeakRef<T> : IDisposable where T : class
{
    // Only an object that came from PolyGlue has owners in native code, so one that C# implements fails with InvalidArgument.
    public PolyGlueWeakRef(T value)
    {
        ArgumentNullException.ThrowIfNull(value);
        var owner = Proxy.Find(value) ?? throw new PolyGlueException(PolyGlueStatus.InvalidArgument, "A weak reference names an object that came from PolyGlue");
        Token weak = default;
        var token = owner.Enter();
        var status = Native.ProviderWeaken(token, &weak, null);
        owner.Exit();
        Failure.Require(status);
        Ticket = new Ticket(weak, TicketKind.Weak).Hold();
    }

    // Keeps a reference that native code lends. An empty one names no object.
    internal PolyGlueWeakRef(Token token)
    {
        Ticket = token.IsEmpty ? null : Ticket.Retain(token, TicketKind.Weak).Hold();
    }

    // Whether this reference names no object at all.
    public bool IsEmpty => Ticket is null;

    internal Ticket? Ticket { get; }

    // The object while it lives, or null after its last owner has gone.
    public T? Lock()
    {
        if (Ticket is null)
        {
            return null;
        }

        Token owner = default;
        uint present = 0;
        var token = Ticket.Enter();
        var status = Native.WeakUpgrade(token, &owner, &present, null);
        Ticket.Exit();
        Failure.Require(status);
        return present == 0 ? null : Interface<T>.Type.Find(new Ticket(owner, TicketKind.Provider));
    }

    // Releases the reference now instead of when the collector finalizes it. Calling it again does nothing.
    public void Dispose()
    {
        Ticket?.Dispose();
    }
}
