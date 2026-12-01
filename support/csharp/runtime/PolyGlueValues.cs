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
        ArgumentNullException.ThrowIfNull(value);
        byte[] bytes;

        try
        {
            bytes = Strict.GetBytes(value);
        }
        catch (EncoderFallbackException)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidArgument);
        }

        WriteBytes(values, index, bytes);
    }

    internal static void WriteBytes(nint values, int index, byte[] value)
    {
        ArgumentNullException.ThrowIfNull(value);
        PolyGlueBytesView view;
        PolyGlueException.Check(PolyGlueBridge.ValuesAllocate(values, (uint)index, (ulong)value.Length, &view));

        if (value.Length > 0)
        {
            value.AsSpan().CopyTo(new Span<byte>(view.Data, value.Length));
        }
    }

    internal static string ReadText(nint values, int index)
    {
        var bytes = Read(values, index);

        try
        {
            return Strict.GetString(bytes);
        }
        catch (DecoderFallbackException)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }
    }

    internal static byte[] ReadBytes(nint values, int index)
    {
        return Read(values, index).ToArray();
    }

    private static ReadOnlySpan<byte> Read(nint values, int index)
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
