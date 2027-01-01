#nullable enable

using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Runtime.CompilerServices;
using System.Text;

namespace PolyGlue.Internal;

// Reads the values of a call one after the other from a block of bytes that native code wrote. The block only lends its tickets, so a value that C# keeps retains its own.
internal sealed unsafe class Reader(BytesView view)
{
    private readonly byte* storedEnd = view.Data + view.Size;
    private byte* storedNext = view.Data;

    // The bytes that native code lends for this call.
    internal List<Loan> Loans { get; } = [];

    internal bool ReadBoolean() => Read<byte>() != 0;
    internal sbyte ReadSByte() => Read<sbyte>();
    internal byte ReadByte() => Read<byte>();
    internal short ReadInt16() => Read<short>();
    internal ushort ReadUInt16() => Read<ushort>();
    internal int ReadInt32() => Read<int>();
    internal uint ReadUInt32() => Read<uint>();
    internal long ReadInt64() => Read<long>();
    internal ulong ReadUInt64() => Read<ulong>();
    internal float ReadSingle() => Read<float>();
    internal double ReadDouble() => Read<double>();
    internal T ReadEnum<T>() where T : unmanaged, Enum => Read<T>();
    internal Token ReadToken() => Read<Token>();
    internal string ReadString() => Encoding.UTF8.GetString(ReadSpan<byte>());
    internal byte[] ReadBytes() => ReadSpan<byte>().ToArray();
    internal T[] ReadArray<T>() where T : unmanaged => ReadSpan<T>().ToArray();
    internal DateOnly ReadDateOnly() => Temporal.Date(ReadInt64());
    internal TimeOnly ReadTimeOnly() => Temporal.Time(ReadInt64());
    internal DateTimeOffset ReadDateTimeOffset() => Temporal.Timestamp(ReadInt64());
    internal TimeSpan ReadTimeSpan() => Temporal.Duration(ReadInt64());
    internal Guid ReadGuid() => new(new ReadOnlySpan<byte>(Take(16), 16), true);

    internal T? ReadNullable<T>(Func<T> read) where T : struct => ReadBoolean() ? read() : null;
    internal T? ReadOptional<T>(Func<T> read) where T : class => ReadBoolean() ? read() : null;

    internal IReadOnlyList<T> ReadList<T>(Func<T> read)
    {
        var items = new T[ReadCount()];

        for (var index = 0; index < items.Length; index++)
        {
            items[index] = read();
        }

        return Array.AsReadOnly(items);
    }

    internal IReadOnlySet<T> ReadSet<T>(Func<T> read)
    {
        var count = ReadCount();
        var items = new HashSet<T>(count);

        for (var index = 0; index < count; index++)
        {
            items.Add(read());
        }

        return new ReadOnlySet<T>(items);
    }

    internal IReadOnlyDictionary<TKey, TValue> ReadMap<TKey, TValue>(Func<TKey> readKey, Func<TValue> readValue) where TKey : notnull
    {
        var count = ReadCount();
        var items = new Dictionary<TKey, TValue>(count);

        for (var index = 0; index < count; index++)
        {
            items.Add(readKey(), readValue());
        }

        return items.AsReadOnly();
    }

    internal PolyGlueResult<TSuccess, TFailure> ReadResult<TSuccess, TFailure>(Func<TSuccess> readValue, Func<TFailure> readError)
    {
        return ReadBoolean() ? PolyGlueResult<TSuccess, TFailure>.Failure(readError()) : PolyGlueResult<TSuccess, TFailure>.Success(readValue());
    }

    // The value of a success that carries nothing.
    internal ValueTuple ReadNothing() => default;

    internal T ReadObject<T>() where T : class => Interface<T>.Type.Read(this);
    internal PolyGlueWeakRef<T> ReadWeakRef<T>() where T : class => new(ReadToken());
    internal PolyGlueData ReadData() => new(Ticket.Retain(ReadToken(), TicketKind.Data));

    // Bytes that native code lends until the call returns.
    internal PolyGlueData ReadView(bool writable)
    {
        var loan = new Loan((byte*)ReadUInt64(), ReadUInt64(), writable);
        Loans.Add(loan);
        return loan.Data;
    }

    // Each item of a stream comes in a block of its own.
    internal IAsyncEnumerable<T> ReadStream<T>(Func<Reader, T> read) => new StreamReader<T>(ReadToken(), read);

    private int ReadCount() => checked((int)ReadUInt32());

    private ReadOnlySpan<T> ReadSpan<T>() where T : unmanaged
    {
        var count = ReadCount();
        var bytes = checked(count * sizeof(T));
        var items = Take(bytes);

        // The block has no padding, so the numbers can start anywhere.
        if ((nuint)items % (nuint)sizeof(T) == 0)
        {
            return new ReadOnlySpan<T>(items, count);
        }

        var copy = new T[count];

        fixed (T* target = copy)
        {
            Buffer.MemoryCopy(items, target, bytes, bytes);
        }

        return copy;
    }

    private T Read<T>() where T : unmanaged => Unsafe.ReadUnaligned<T>(Take(sizeof(T)));

    private byte* Take(int size)
    {
        if (size > storedEnd - storedNext)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }

        var data = storedNext;
        storedNext += size;
        return data;
    }
}
