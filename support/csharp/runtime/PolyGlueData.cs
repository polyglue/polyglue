#nullable enable

using System;

namespace PolyGlue;

// Shared native bytes that several languages read and write without copying. C# fills and reads them only through explicit copies, which the runtime counts. The collector releases the bytes, and Dispose releases them at once.
public sealed unsafe class PolyGlueData : IDisposable
{
    private readonly PolyGlueDataHandle storedHandle;

    private PolyGlueData(PolyGlueDataHandle handle)
    {
        storedHandle = handle;
    }

    internal PolyGlueDataHandle Handle => storedHandle;

    // New zero-filled shared bytes of a size.
    public static PolyGlueData Allocate(long size)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(size);
        PolyGlueHost.EnsureReady();
        var token = PolyGlueOwner.Allocate();
        return new PolyGlueData(PolyGlueDataHandle.Take(token, PolyGlueBridge.DataAllocate((ulong)size, token)));
    }

    // New shared bytes that hold a copy of a span.
    public static PolyGlueData Copy(ReadOnlySpan<byte> bytes)
    {
        PolyGlueHost.EnsureReady();
        var token = PolyGlueOwner.Allocate();

        fixed (byte* data = bytes)
        {
            return new PolyGlueData(PolyGlueDataHandle.Take(token, PolyGlueBridge.DataCopy(data, (ulong)bytes.Length, token)));
        }
    }

    // The copies into and out of shared bytes so far, and their size, so a check can prove a call copied nothing.
    public static (long Copies, long Bytes) CopyCount()
    {
        PolyGlueHost.EnsureReady();
        ulong copies = 0;
        ulong bytes = 0;
        PolyGlueBridge.DataCopyCount(&copies, &bytes);
        return ((long)copies, (long)bytes);
    }

    public long Size
    {
        get
        {
            ulong size = 0;
            var token = Enter();

            try
            {
                Check(PolyGlueBridge.DataSize(token, &size));
            }
            finally
            {
                storedHandle.DangerousRelease();
            }

            return (long)size;
        }
    }

    // A copy of the shared bytes.
    public byte[] ToArray()
    {
        var bytes = new byte[Size];
        var token = Enter();

        try
        {
            fixed (byte* destination = bytes)
            {
                Check(PolyGlueBridge.DataRead(token, destination, (ulong)bytes.Length));
            }
        }
        finally
        {
            storedHandle.DangerousRelease();
        }

        return bytes;
    }

    // Copies bytes into the shared storage at an offset. Bytes past its end fail with InvalidArgument, and storage another owner shares is read-only and fails with InvalidState.
    public void Write(ReadOnlySpan<byte> bytes, long offset = 0)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(offset);
        var token = Enter();

        try
        {
            fixed (byte* source = bytes)
            {
                Check(PolyGlueBridge.DataWrite(token, (ulong)offset, source, (ulong)bytes.Length));
            }
        }
        finally
        {
            storedHandle.DangerousRelease();
        }
    }

    // Shared bytes that cover a range of these bytes.
    public PolyGlueData Slice(long offset, long length)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(offset);
        ArgumentOutOfRangeException.ThrowIfNegative(length);
        var slice = PolyGlueOwner.Allocate();
        var token = Enter();
        uint status;

        try
        {
            status = PolyGlueBridge.DataSlice(token, (ulong)offset, (ulong)length, slice);
        }
        finally
        {
            storedHandle.DangerousRelease();
        }

        return new PolyGlueData(PolyGlueDataHandle.Take(slice, status));
    }

    // Releases the native reference now instead of when the collector finalizes it. Calling it again does nothing.
    public void Dispose()
    {
        storedHandle.Dispose();
    }

    // Adopts a DataRef a native call returned.
    internal static PolyGlueData Adopt(ulong* words, int offset)
    {
        return new PolyGlueData(PolyGlueDataHandle.Adopt(words, offset));
    }

    // Borrows the bytes a native caller lent a C# implementation for its call. The loan ends when the call returns, and every later use throws StaleHandle.
    internal static PolyGlueData Borrow(ulong* words, int offset)
    {
        return new PolyGlueData(PolyGlueDataHandle.Borrow(words, offset));
    }

    // Retains a DataRef a native caller lent a C# implementation, so the implementation may keep it after its call.
    internal static PolyGlueData Retain(ulong* words, int offset)
    {
        var token = PolyGlueOwner.Allocate();
        return new PolyGlueData(PolyGlueDataHandle.Take(token, PolyGlueBridge.DataRetain((PolyGlueToken*)(words + offset), token)));
    }

    // Inside a value, a caller lends the bytes through its call, and a C# implementation that has no call transfers them.
    internal static void Encode(PolyGlueData data, PolyGlueCall? call, ulong* words, int offset)
    {
        if (call is null)
        {
            Transfer(data, words, offset);
            return;
        }

        call.Lend(data, words, offset);
    }

    // Inside a value, a C# implementation retains the bytes its caller lent, and a caller adopts the bytes a native call returned.
    internal static PolyGlueData Decode(ulong* words, int offset, bool retain)
    {
        return retain ? Retain(words, offset) : Adopt(words, offset);
    }

    // Hands native code a new owner of the bytes a C# implementation returns, which native code releases.
    internal static void Transfer(PolyGlueData data, ulong* words, int offset)
    {
        ArgumentNullException.ThrowIfNull(data);
        var token = data.Enter();

        try
        {
            Check(PolyGlueBridge.DataRetain(token, (PolyGlueToken*)(words + offset)));
        }
        finally
        {
            data.storedHandle.DangerousRelease();
        }
    }

    // Leases the reference until the caller releases it, so a concurrent Dispose cannot release it meanwhile. A disposed buffer throws ObjectDisposedException.
    private PolyGlueToken* Enter()
    {
        var added = false;
        storedHandle.DangerousAddRef(ref added);
        return storedHandle.Token;
    }

    private static void Check(uint status)
    {
        if (status != (uint)PolyGlueStatus.Ok)
        {
            throw PolyGlueException.From(status);
        }
    }
}
