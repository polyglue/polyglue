#nullable enable

using System;

namespace PolyGlue.Internal;

// Bytes that native code lends a C# object for one call. Every later use of them fails with StaleHandle.
internal sealed unsafe class Loan : IDisposable
{
    private readonly Token storedToken;

    internal Loan(byte* data, ulong size, bool writable)
    {
        Token token = default;
        Failure.Require(Native.DataLend(Attachment.Context, data, size, writable ? (byte)1 : (byte)0, &token, null));
        storedToken = token;
        Data = new PolyGlueData(new Ticket(token, TicketKind.Data));
    }

    internal PolyGlueData Data { get; }

    public void Dispose()
    {
        _ = Native.DataRevoke(storedToken, null);
    }
}
