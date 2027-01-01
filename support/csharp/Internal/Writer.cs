#nullable enable

using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

namespace PolyGlue.Internal;

// Writes the values of a call one after the other to a block of bytes that native code reads. The block lends the tickets it names until the writer is disposed.
internal sealed unsafe class Writer : IDisposable
{
    private const int MaximumDepth = 256;
    private static readonly UTF8Encoding Text = new(false, true);
    private readonly List<Ticket> storedEntered = [];
    private readonly List<Ticket> storedOwned = [];
    private readonly List<Token> storedStreams = [];
    private byte[] storedBytes = new byte[128];
    private int storedSize;
    private int storedDepth;

    // The shared bytes that a call lends as views.
    internal List<View> Views { get; } = [];

    internal ReadOnlySpan<byte> Bytes => storedBytes.AsSpan(0, storedSize);

    internal void Write(bool value) => Append<byte>(value ? (byte)1 : (byte)0);
    internal void Write(sbyte value) => Append(value);
    internal void Write(byte value) => Append(value);
    internal void Write(short value) => Append(value);
    internal void Write(ushort value) => Append(value);
    internal void Write(int value) => Append(value);
    internal void Write(uint value) => Append(value);
    internal void Write(long value) => Append(value);
    internal void Write(ulong value) => Append(value);
    internal void Write(float value) => Append(value);
    internal void Write(double value) => Append(value);
    internal void Write<T>(T value) where T : unmanaged, Enum => Append(value);
    internal void Write(Token value) => Append(value);
    internal void Write(DateOnly value) => Append(Temporal.Date(value));
    internal void Write(TimeOnly value) => Append(Temporal.Time(value));
    internal void Write(DateTimeOffset value) => Append(Temporal.Timestamp(value));
    internal void Write(TimeSpan value) => Append(Temporal.Duration(value));
    internal void Write(Guid value) => value.TryWriteBytes(Take(16), true, out _);
    internal void Write(byte[] value) => WriteArray(value);

    internal void Write(string value)
    {
        ArgumentNullException.ThrowIfNull(value);

        try
        {
            var size = Text.GetByteCount(value);
            Append(size);
            Text.GetBytes(value, Take(size));
        }
        catch (EncoderFallbackException)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidArgument, "The text holds an unpaired surrogate");
        }
    }

    internal void WriteArray<T>(T[] value) where T : unmanaged
    {
        ArgumentNullException.ThrowIfNull(value);
        Append(value.Length);
        var bytes = MemoryMarshal.AsBytes(value.AsSpan());
        bytes.CopyTo(Take(bytes.Length));
    }

    internal void WriteOptional<T>(T? value, Action<T> write) where T : struct
    {
        Write(value.HasValue);

        if (value is { } present)
        {
            write(present);
        }
    }

    internal void WriteOptional<T>(T? value, Action<T> write) where T : class
    {
        Write(value is not null);

        if (value is not null)
        {
            write(value);
        }
    }

    internal void WriteList<T>(IReadOnlyList<T> value, Action<T> write)
    {
        ArgumentNullException.ThrowIfNull(value);
        WriteItems(value.Count, value, write);
    }

    internal void WriteSet<T>(IReadOnlySet<T> value, Action<T> write)
    {
        ArgumentNullException.ThrowIfNull(value);
        WriteItems(value.Count, value, write);
    }

    internal void WriteMap<TKey, TValue>(IReadOnlyDictionary<TKey, TValue> value, Action<TKey> writeKey, Action<TValue> writeValue)
    {
        ArgumentNullException.ThrowIfNull(value);

        WriteItems(value.Count, value, entry =>
        {
            writeKey(entry.Key);
            writeValue(entry.Value);
        });
    }

    internal void WriteResult<TSuccess, TFailure>(PolyGlueResult<TSuccess, TFailure> value, Action<TSuccess> writeValue, Action<TFailure> writeError)
    {
        ArgumentNullException.ThrowIfNull(value);
        Write(!value.IsSuccess);

        if (value.IsSuccess)
        {
            writeValue(value.Value);
        }
        else
        {
            writeError(value.Error);
        }
    }

    // The value of a success that carries nothing.
    internal void WriteNothing(ValueTuple value)
    {
    }

    internal void WriteObject<T>(T value) where T : class => Interface<T>.Type.Write(this, value);

    internal void Write<T>(PolyGlueWeakRef<T> value) where T : class
    {
        ArgumentNullException.ThrowIfNull(value);

        if (value.Ticket is null)
        {
            Write(default(Token));
        }
        else
        {
            Lend(value.Ticket);
        }
    }

    internal void Write(PolyGlueData value)
    {
        ArgumentNullException.ThrowIfNull(value);
        Lend(value.Ticket);
    }

    // Leaves room for the address and the size, which the call fills in while it reads or writes the bytes in place.
    internal void WriteView(PolyGlueData value, bool writable)
    {
        ArgumentNullException.ThrowIfNull(value);
        Views.Add(new View(storedSize, Enter(value.Ticket), writable));
        Take(sizeof(ulong) * 2).Clear();
    }

    // The reader of the stream takes its source over.
    internal void WriteStream<T>(IAsyncEnumerable<T> value, Action<Writer, T> write)
    {
        ArgumentNullException.ThrowIfNull(value);
        var source = StreamProducer<T>.Start(value, write);
        storedStreams.Add(source);
        Write(source);
    }

    // Writes a ticket that C# keeps.
    internal void Lend(Ticket ticket) => Write(Enter(ticket));

    // Writes a ticket that only this block needs.
    internal void Give(Ticket ticket)
    {
        storedOwned.Add(ticket);
        Lend(ticket);
    }

    // Writes one value and hands its block to a function of the runtime, which copies it.
    internal static PolyGlueStatus Send<T>(T value, Action<Writer, T> write, BlockSender send, out nint details)
    {
        using var writer = new Writer();
        write(writer, value);
        nint failure = 0;
        PolyGlueStatus status;

        fixed (byte* bytes = writer.Bytes)
        {
            var block = new BytesView(bytes, (ulong)writer.Bytes.Length);
            status = send(&block, (ulong)sizeof(BytesView), &failure);
        }

        if (status == PolyGlueStatus.Ok)
        {
            writer.Sent();
        }

        details = failure;
        return status;
    }

    // Native code took the block, and with it the sources of its streams.
    internal void Sent()
    {
        storedStreams.Clear();
    }

    // The runtime ignores the source of a stream that native code took over before the call failed.
    public void Dispose()
    {
        foreach (var source in storedStreams)
        {
            _ = Native.StreamRelease(source, null);
        }

        foreach (var ticket in storedEntered)
        {
            ticket.Exit();
        }

        foreach (var ticket in storedOwned)
        {
            ticket.Dispose();
        }
    }

    private Token Enter(Ticket ticket)
    {
        var token = ticket.Enter();
        storedEntered.Add(ticket);
        return token;
    }

    // Only a collection can hold itself, so its depth ends the recursion before the stack does.
    private void WriteItems<T>(int count, IEnumerable<T> items, Action<T> write)
    {
        if (storedDepth == MaximumDepth)
        {
            throw new PolyGlueException(PolyGlueStatus.ResourceExhausted, "The value is nested too deeply");
        }

        storedDepth++;
        Append(count);

        foreach (var item in items)
        {
            write(item);
        }

        storedDepth--;
    }

    private void Append<T>(T value) where T : unmanaged
    {
        Unsafe.WriteUnaligned(ref MemoryMarshal.GetReference(Take(sizeof(T))), value);
    }

    private Span<byte> Take(int size)
    {
        var start = storedSize;
        storedSize = checked(start + size);

        if (storedSize > storedBytes.Length)
        {
            Array.Resize(ref storedBytes, (int)Math.Min(Array.MaxLength, Math.Max(storedSize, storedBytes.Length * 2L)));
        }

        return storedBytes.AsSpan(start, size);
    }
}
