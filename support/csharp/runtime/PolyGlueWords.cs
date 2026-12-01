#nullable enable

using System;

namespace PolyGlue;

// Scalars cross as 64-bit words. Signed integers are sign-extended, floats keep their IEEE 754 bits and a bool is 0 or 1.
internal static class PolyGlueWords
{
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
}
