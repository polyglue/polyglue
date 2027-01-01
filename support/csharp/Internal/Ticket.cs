#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// Owns one object of the runtime: an implementation, a weak reference, shared bytes or one side of a stream. Disposing it, or finalizing it when it was never disposed, releases the object once.
internal sealed unsafe class Ticket : SafeHandle
{
    private readonly Token storedToken;
    private readonly TicketKind storedKind;

    // Takes over a token that nothing else releases.
    internal Ticket(Token token, TicketKind kind) : base(0, true)
    {
        storedToken = token;
        storedKind = kind;
        SetHandle(token.IsEmpty ? 0 : 1);
    }

    public override bool IsInvalid => handle == 0;

    // Keeps an object that native code only lends.
    internal static Ticket Retain(Token token, TicketKind kind)
    {
        Token retained = default;

        Failure.Require(kind switch
        {
            TicketKind.Provider => Native.ProviderRetain(token, &retained, null),
            TicketKind.Weak => Native.WeakRetain(token, &retained, null),
            _ => Native.DataRetain(token, &retained, null),
        });

        return new Ticket(retained, kind);
    }

    // Marks the ticket as one that C# keeps, so a use of it fails with ClosedAttachment once C# closed.
    internal Ticket Hold()
    {
        var status = Native.AttachmentHold(Attachment.Scope, storedToken, null);

        if (status == PolyGlueStatus.Ok)
        {
            return this;
        }

        Dispose();
        throw Failure.Read(status);
    }

    // The token for one use, which Exit ends. A concurrent dispose waits for the exit, and a disposed ticket throws ObjectDisposedException.
    internal Token Enter()
    {
        var entered = false;
        DangerousAddRef(ref entered);
        return storedToken;
    }

    internal void Exit()
    {
        DangerousRelease();
    }

    protected override bool ReleaseHandle()
    {
        var status = storedKind switch
        {
            TicketKind.Provider => Native.ProviderRelease(storedToken, null),
            TicketKind.Weak => Native.WeakRelease(storedToken, null),
            TicketKind.Data => Native.DataRelease(storedToken, null),
            _ => Native.StreamRelease(storedToken, null),
        };

        return status == PolyGlueStatus.Ok;
    }
}
