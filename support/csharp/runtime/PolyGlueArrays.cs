#nullable enable

using System;
using System.Runtime.InteropServices;

namespace PolyGlue;

// A scalar array crosses as its elements in native byte order in one byte slot. A bool crosses as one byte that is 0 or 1, and an enum or flags element as its 32-bit word.
internal static unsafe class PolyGlueArrays
{
    internal static void Write<T>(nint values, int index, T[] items) where T : unmanaged
    {
        ArgumentNullException.ThrowIfNull(items);
        PolyGlueValues.Write(values, index, MemoryMarshal.AsBytes(items.AsSpan()));
    }

    internal static T[] Read<T>(nint values, int index) where T : unmanaged
    {
        var bytes = PolyGlueValues.View(values, index);

        if (bytes.Length % sizeof(T) != 0)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }

        return MemoryMarshal.Cast<byte, T>(bytes).ToArray();
    }

    internal static void WriteBools(nint values, int index, bool[] items)
    {
        ArgumentNullException.ThrowIfNull(items);
        var bytes = new byte[items.Length];

        for (var at = 0; at < items.Length; at++)
        {
            bytes[at] = items[at] ? (byte)1 : (byte)0;
        }

        PolyGlueValues.Write(values, index, bytes);
    }

    internal static bool[] ReadBools(nint values, int index)
    {
        var bytes = PolyGlueValues.View(values, index);
        var items = new bool[bytes.Length];

        for (var at = 0; at < bytes.Length; at++)
        {
            items[at] = PolyGlueWords.DecodeBool(bytes[at]);
        }

        return items;
    }

    // Each enum or flags element is checked by its codec before it is packed.
    internal static void WriteWords<T>(nint values, int index, T[] items, Func<T, uint> encode)
    {
        ArgumentNullException.ThrowIfNull(items);
        var words = new uint[items.Length];

        for (var at = 0; at < items.Length; at++)
        {
            words[at] = encode(items[at]);
        }

        PolyGlueValues.Write(values, index, MemoryMarshal.AsBytes(words.AsSpan()));
    }

    internal static T[] ReadWords<T>(nint values, int index, Func<ulong, T> decode)
    {
        var words = Read<uint>(values, index);
        var items = new T[words.Length];

        for (var at = 0; at < words.Length; at++)
        {
            items[at] = decode(words[at]);
        }

        return items;
    }
}
