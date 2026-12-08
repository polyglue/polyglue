#nullable enable

using System;
using System.Buffers.Binary;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.IO;
using System.Runtime.InteropServices;

namespace PolyGlue;

// Lists, sets and maps cross as one packed byte slot. Lists of text or bytes pack a little-endian count, the end offset of every element and the element bytes. Any other element packs, in the layout of polyglue::detail::RecordListWords, the count and then each element's words and the size and bytes of each of its byte slots, with an absent slot as the largest word.
internal static unsafe class PolyGlueLists
{
    private const ulong Absent = ulong.MaxValue;

    internal static void WriteTexts(nint values, int index, IReadOnlyList<string> items)
    {
        ArgumentNullException.ThrowIfNull(items);
        var encoded = new byte[items.Count][];

        for (var at = 0; at < items.Count; at++)
        {
            encoded[at] = PolyGlueValues.EncodeText(items[at]);
        }

        Pack(values, index, encoded);
    }

    internal static IReadOnlyList<string> ReadTexts(nint values, int index)
    {
        var items = Unpack(values, index);
        var texts = new string[items.Length];

        for (var at = 0; at < items.Length; at++)
        {
            texts[at] = PolyGlueValues.DecodeText(items[at]);
        }

        return Array.AsReadOnly(texts);
    }

    internal static void WriteBytes(nint values, int index, IReadOnlyList<byte[]> items)
    {
        ArgumentNullException.ThrowIfNull(items);
        var copied = new byte[items.Count][];

        for (var at = 0; at < items.Count; at++)
        {
            ArgumentNullException.ThrowIfNull(items[at]);
            copied[at] = items[at];
        }

        Pack(values, index, copied);
    }

    internal static IReadOnlyList<byte[]> ReadBytes(nint values, int index)
    {
        return Array.AsReadOnly(Unpack(values, index));
    }

    // Each element is written into its own words and byte values, which are packed one after another.
    internal static void WriteElements<T>(nint values, int index, IEnumerable<T> items, int width, int[] slots, PolyGlueElementWriter<T> write)
    {
        ArgumentNullException.ThrowIfNull(items);
        var elements = new List<T>(items);
        using var packed = new MemoryStream();
        var words = new ulong[Math.Max(width, 1)];
        Append(packed, (ulong)elements.Count);

        foreach (var item in elements)
        {
            Array.Clear(words);
            var elementValues = slots.Length > 0 ? PolyGlueBridge.ValuesCreate((uint)width) : 0;

            if (slots.Length > 0 && elementValues == 0)
            {
                throw new PolyGlueException(PolyGlueStatus.ResourceExhausted);
            }

            try
            {
                fixed (ulong* elementWords = words)
                {
                    write(item, elementWords, elementValues);
                }

                for (var at = 0; at < width; at++)
                {
                    Append(packed, words[at]);
                }

                foreach (var slot in slots)
                {
                    AppendSlot(packed, elementValues, slot);
                }
            }
            finally
            {
                if (elementValues != 0)
                {
                    PolyGlueBridge.ValuesRelease(elementValues);
                }
            }
        }

        PolyGlueValues.Write(values, index, packed.GetBuffer().AsSpan(0, (int)packed.Length));
    }

    internal static List<T> ReadElements<T>(nint values, int index, int width, int[] slots, PolyGlueElementReader<T> read)
    {
        var packed = PolyGlueValues.View(values, index);
        var position = 0;
        var count = NextWord(packed, ref position);
        var smallest = 8L * (width + slots.Length);

        // An element of no words and no slots takes no bytes, so its count is bounded like the elements of any other list.
        var limit = smallest > 0 ? (ulong)((packed.Length - position) / smallest) : (ulong)packed.Length;

        if (count > limit)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }

        var items = new List<T>((int)count);
        var words = new ulong[Math.Max(width, 1)];

        for (ulong element = 0; element < count; element++)
        {
            for (var at = 0; at < width; at++)
            {
                words[at] = NextWord(packed, ref position);
            }

            var elementValues = slots.Length > 0 ? PolyGlueBridge.ValuesCreate((uint)width) : 0;

            if (slots.Length > 0 && elementValues == 0)
            {
                throw new PolyGlueException(PolyGlueStatus.ResourceExhausted);
            }

            try
            {
                foreach (var slot in slots)
                {
                    ReadSlot(packed, ref position, elementValues, slot);
                }

                fixed (ulong* elementWords = words)
                {
                    items.Add(read(elementWords, elementValues));
                }
            }
            finally
            {
                if (elementValues != 0)
                {
                    PolyGlueBridge.ValuesRelease(elementValues);
                }
            }
        }

        return items;
    }

    internal static IReadOnlyList<T> ReadList<T>(nint values, int index, int width, int[] slots, PolyGlueElementReader<T> read)
    {
        return ReadElements(values, index, width, slots, read).AsReadOnly();
    }

    // A set or map that holds the same key twice is not a set or map native code would send.
    internal static IReadOnlySet<T> ReadSet<T>(nint values, int index, int width, int[] slots, PolyGlueElementReader<T> read)
    {
        var items = ReadElements(values, index, width, slots, read);
        var set = new HashSet<T>(items);

        if (set.Count != items.Count)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }

        return new ReadOnlySet<T>(set);
    }

    internal static IReadOnlyDictionary<TKey, TValue> ReadMap<TKey, TValue>(nint values, int index, int width, int[] slots, PolyGlueElementReader<KeyValuePair<TKey, TValue>> read) where TKey : notnull
    {
        var map = new Dictionary<TKey, TValue>();

        foreach (var entry in ReadElements(values, index, width, slots, read))
        {
            if (!map.TryAdd(entry.Key, entry.Value))
            {
                throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
            }
        }

        return new ReadOnlyDictionary<TKey, TValue>(map);
    }

    private static void Pack(nint values, int index, byte[][] items)
    {
        using var packed = new MemoryStream();
        ulong end = 0;
        Append(packed, (ulong)items.Length);

        foreach (var item in items)
        {
            end += (ulong)item.Length;
            Append(packed, end);
        }

        foreach (var item in items)
        {
            packed.Write(item);
        }

        PolyGlueValues.Write(values, index, packed.GetBuffer().AsSpan(0, (int)packed.Length));
    }

    private static byte[][] Unpack(nint values, int index)
    {
        var packed = PolyGlueValues.View(values, index);
        var position = 0;
        var count = NextWord(packed, ref position);

        if (count > (ulong)(packed.Length / 8))
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }

        var start = (long)(count + 1) * 8;
        var items = new byte[(int)count][];
        ulong previous = 0;

        for (var at = 0; at < items.Length; at++)
        {
            var end = NextWord(packed, ref position);

            if (end < previous || end > (ulong)(packed.Length - start))
            {
                throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
            }

            items[at] = packed.Slice((int)(start + (long)previous), (int)(end - previous)).ToArray();
            previous = end;
        }

        return items;
    }

    private static void AppendSlot(MemoryStream packed, nint values, int slot)
    {
        PolyGlueBytesView view;

        if (PolyGlueBridge.ValuesRead(values, (uint)slot, &view) != (uint)PolyGlueStatus.Ok)
        {
            Append(packed, Absent);
            return;
        }

        if (view.Size > int.MaxValue)
        {
            throw new PolyGlueException(PolyGlueStatus.ResourceExhausted);
        }

        Append(packed, view.Size);
        packed.Write(view.Size == 0 ? ReadOnlySpan<byte>.Empty : new ReadOnlySpan<byte>(view.Data, (int)view.Size));
    }

    private static void ReadSlot(ReadOnlySpan<byte> packed, ref int position, nint values, int slot)
    {
        var size = NextWord(packed, ref position);

        if (size == Absent)
        {
            return;
        }

        if (size > (ulong)(packed.Length - position))
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }

        PolyGlueValues.Write(values, slot, packed.Slice(position, (int)size));
        position += (int)size;
    }

    private static ulong NextWord(ReadOnlySpan<byte> packed, ref int position)
    {
        if (packed.Length - position < 8)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }

        var word = BinaryPrimitives.ReadUInt64LittleEndian(packed.Slice(position, 8));
        position += 8;
        return word;
    }

    private static void Append(MemoryStream packed, ulong word)
    {
        Span<byte> bytes = stackalloc byte[8];
        BinaryPrimitives.WriteUInt64LittleEndian(bytes, word);
        packed.Write(bytes);
    }
}
