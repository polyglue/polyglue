#nullable enable

using System;
using System.Text;

namespace PolyGlue;

// Text and bytes cross in byte slots next to the words. Text is strict UTF-8 in both directions.
internal static unsafe class PolyGlueValues
{
    private static readonly UTF8Encoding Strict = new(false, true);

    internal static void WriteText(nint values, int index, string value)
    {
        WriteBytes(values, index, EncodeText(value));
    }

    internal static byte[] EncodeText(string value)
    {
        ArgumentNullException.ThrowIfNull(value);

        try
        {
            return Strict.GetBytes(value);
        }
        catch (EncoderFallbackException)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidArgument, "The text holds an unpaired surrogate");
        }
    }

    internal static string DecodeText(ReadOnlySpan<byte> bytes)
    {
        try
        {
            return Strict.GetString(bytes);
        }
        catch (DecoderFallbackException)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }
    }

    internal static void WriteBytes(nint values, int index, byte[] value)
    {
        ArgumentNullException.ThrowIfNull(value);
        Write(values, index, value);
    }

    // Copies bytes into a new byte slot, which fails when the slot is already filled.
    internal static void Write(nint values, int index, ReadOnlySpan<byte> bytes)
    {
        PolyGlueBytesView view;
        PolyGlueException.Check(PolyGlueBridge.ValuesAllocate(values, (uint)index, (ulong)bytes.Length, &view));

        if (bytes.Length > 0)
        {
            bytes.CopyTo(new Span<byte>(view.Data, bytes.Length));
        }
    }

    internal static string ReadText(nint values, int index)
    {
        return DecodeText(View(values, index));
    }

    internal static byte[] ReadBytes(nint values, int index)
    {
        return View(values, index).ToArray();
    }

    // The bytes of a filled byte slot, valid while the byte values live.
    internal static ReadOnlySpan<byte> View(nint values, int index)
    {
        PolyGlueBytesView view;
        var status = PolyGlueBridge.ValuesRead(values, (uint)index, &view);

        if (status != (uint)PolyGlueStatus.Ok || view.Size > int.MaxValue)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }

        return view.Size == 0 ? ReadOnlySpan<byte>.Empty : new ReadOnlySpan<byte>(view.Data, (int)view.Size);
    }
}
