#nullable enable

using System;
using System.Buffers.Binary;

namespace PolyGlue;

// Scalars cross as 64-bit words. Signed integers are sign-extended, floats keep their IEEE 754 bits and a bool is 0 or 1. A date is its signed day count since 1970-01-01, an instant its microseconds and a duration its nanoseconds, and a uuid crosses as two words, bytes 0 to 7 and then 8 to 15, each most significant byte first.
internal static unsafe class PolyGlueWords
{
    private const int EpochDayNumber = 719_162;
    internal static ulong EncodeBool(bool value)
    {
        return value ? 1UL : 0UL;
    }

    internal static bool DecodeBool(ulong word)
    {
        return word switch
        {
            0UL => false,
            1UL => true,
            _ => throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor),
        };
    }

    internal static ulong EncodeSigned(long value)
    {
        return unchecked((ulong)value);
    }

    internal static ulong EncodeFloat32(float value)
    {
        return BitConverter.SingleToUInt32Bits(value);
    }

    internal static ulong EncodeFloat64(double value)
    {
        return BitConverter.DoubleToUInt64Bits(value);
    }

    internal static float DecodeFloat32(ulong word)
    {
        return BitConverter.UInt32BitsToSingle(unchecked((uint)word));
    }

    internal static double DecodeFloat64(ulong word)
    {
        return BitConverter.UInt64BitsToDouble(word);
    }

    internal static ulong EncodeDate(DateOnly value)
    {
        return unchecked((ulong)(long)(value.DayNumber - EpochDayNumber));
    }

    // Native dates may count days outside the years 1 to 9999 of DateOnly, and such a day is an invalid descriptor.
    internal static DateOnly DecodeDate(ulong word)
    {
        var day = unchecked((long)word) + EpochDayNumber;

        if (day < DateOnly.MinValue.DayNumber || day > DateOnly.MaxValue.DayNumber)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
        }

        return DateOnly.FromDayNumber((int)day);
    }

    internal static ulong EncodeTimestamp(PolyGlueTimestamp value)
    {
        return unchecked((ulong)value.Microseconds);
    }

    internal static PolyGlueTimestamp DecodeTimestamp(ulong word)
    {
        return new PolyGlueTimestamp(unchecked((long)word));
    }

    internal static ulong EncodeDuration(PolyGlueDuration value)
    {
        return unchecked((ulong)value.Nanoseconds);
    }

    internal static PolyGlueDuration DecodeDuration(ulong word)
    {
        return new PolyGlueDuration(unchecked((long)word));
    }

    internal static void EncodeUuid(Guid value, ulong* words, int offset)
    {
        Span<byte> bytes = stackalloc byte[16];
        value.TryWriteBytes(bytes, true, out _);
        words[offset] = BinaryPrimitives.ReadUInt64BigEndian(bytes[..8]);
        words[offset + 1] = BinaryPrimitives.ReadUInt64BigEndian(bytes[8..]);
    }

    internal static Guid DecodeUuid(ulong* words, int offset)
    {
        Span<byte> bytes = stackalloc byte[16];
        BinaryPrimitives.WriteUInt64BigEndian(bytes[..8], words[offset]);
        BinaryPrimitives.WriteUInt64BigEndian(bytes[8..], words[offset + 1]);
        return new Guid(bytes, true);
    }
}
