#nullable enable

using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using PolyGlue.Internal;

namespace PolyGlue;

// Shared native bytes that several languages read and write without copying. C# fills and reads them only through explicit copies, which the runtime counts. The collector releases the bytes, and Dispose releases them at once.
public sealed unsafe class PolyGlueData : IDisposable
{
    internal PolyGlueData(Ticket ticket)
    {
        Ticket = ticket;
    }

    public long Size
    {
        get
        {
            ulong size = 0;
            var token = Ticket.Enter();
            var status = Native.DataSize(token, &size, null);
            Ticket.Exit();
            Failure.Require(status);
            return (long)size;
        }
    }

    internal Ticket Ticket { get; }

    // New zero-filled shared bytes of a size.
    public static PolyGlueData Allocate(long size)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(size);
        Token owner = default;
        Failure.Require(Native.DataAllocate(Attachment.Context, (ulong)size, &owner, null));
        return new PolyGlueData(new Ticket(owner, TicketKind.Data));
    }

    // New shared bytes that hold a copy of a span.
    public static PolyGlueData Copy(ReadOnlySpan<byte> bytes)
    {
        Token owner = default;

        fixed (byte* data = bytes)
        {
            Failure.Require(Native.DataCopy(Attachment.Context, new BytesView(data, (ulong)bytes.Length), &owner, null));
        }

        return new PolyGlueData(new Ticket(owner, TicketKind.Data));
    }

    // The copies into and out of shared bytes so far, and their size, so a check can prove a call copied nothing.
    public static (long Copies, long Bytes) CopyCount()
    {
        Attachment.Require();
        ulong copies = 0;
        ulong bytes = 0;
        Native.DataCopyCount(&copies, &bytes);
        return ((long)copies, (long)bytes);
    }

    // A copy of the shared bytes.
    public byte[] ToArray()
    {
        var bytes = new byte[Size];

        fixed (byte* data = bytes)
        {
            var target = new BytesView(data, (ulong)bytes.Length);
            var token = Ticket.Enter();
            var status = Native.DataRead(token, &CopyOut, (nint)(&target), null);
            Ticket.Exit();
            Failure.Require(status);
        }

        return bytes;
    }

    // Copies bytes into the shared storage at an offset. Bytes past its end fail with InvalidArgument, and storage another owner shares is read-only and fails with InvalidState.
    public void Write(ReadOnlySpan<byte> bytes, long offset = 0)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(offset);

        if (offset > Size - bytes.Length)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidArgument, "The bytes end after the shared storage");
        }

        fixed (byte* data = bytes)
        {
            var source = (new BytesView(data, (ulong)bytes.Length), offset);
            var token = Ticket.Enter();
            var status = Native.DataWrite(token, &CopyIn, (nint)(&source), null);
            Ticket.Exit();
            Failure.Require(status);
        }
    }

    // Shared bytes that cover a range of these bytes.
    public PolyGlueData Slice(long offset, long length)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(offset);
        ArgumentOutOfRangeException.ThrowIfNegative(length);
        Token slice = default;
        var token = Ticket.Enter();
        var status = Native.DataSlice(token, (ulong)offset, (ulong)length, &slice, null);
        Ticket.Exit();
        Failure.Require(status);
        return new PolyGlueData(new Ticket(slice, TicketKind.Data));
    }

    // Releases the native reference now instead of when the collector finalizes it. Calling it again does nothing.
    public void Dispose()
    {
        Ticket.Dispose();
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static PolyGlueStatus CopyOut(nint cookie, BytesView bytes)
    {
        var target = (BytesView*)cookie;
        Buffer.MemoryCopy(bytes.Data, target->Data, target->Size, bytes.Size);
        return PolyGlueStatus.Ok;
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static PolyGlueStatus CopyIn(nint cookie, BytesView bytes)
    {
        var (source, offset) = *((BytesView, long)*)cookie;
        Buffer.MemoryCopy(source.Data, bytes.Data + offset, bytes.Size - (ulong)offset, source.Size);
        return PolyGlueStatus.Ok;
    }
}
