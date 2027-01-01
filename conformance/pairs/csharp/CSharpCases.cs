using System;
using System.Linq;

namespace Conformance.CSharp;

// The case values of C#, written apart from those of every other host.
internal static class CSharpCases
{
    internal static readonly (string Id, bool Value)[] Booleans = [("scalars.bool.false", false), ("scalars.bool.true", true)];
    internal static readonly (string Id, sbyte Value)[] Int8 = Integers("int8", sbyte.MinValue, sbyte.MaxValue);
    internal static readonly (string Id, short Value)[] Int16 = Integers("int16", short.MinValue, short.MaxValue);
    internal static readonly (string Id, int Value)[] Int32 = Integers("int32", int.MinValue, int.MaxValue);
    internal static readonly (string Id, long Value)[] Int64 = Integers("int64", long.MinValue, long.MaxValue);
    internal static readonly (string Id, byte Value)[] Uint8 = Integers("uint8", byte.MinValue, byte.MaxValue);
    internal static readonly (string Id, ushort Value)[] Uint16 = Integers("uint16", ushort.MinValue, ushort.MaxValue);
    internal static readonly (string Id, uint Value)[] Uint32 = Integers("uint32", uint.MinValue, uint.MaxValue);
    internal static readonly (string Id, ulong Value)[] Uint64 = Integers("uint64", ulong.MinValue, ulong.MaxValue);
    internal static readonly (string Id, float Value)[] Float32 = Floats("float32", -0.0f, float.NaN, float.PositiveInfinity, float.Epsilon, float.MaxValue);
    internal static readonly (string Id, double Value)[] Float64 = Floats("float64", -0.0, double.NaN, double.PositiveInfinity, double.Epsilon, double.MaxValue);

    // The accents of the word are separate code points, so a host that normalizes text fails.
    internal static readonly (string Id, string Value)[] Texts = [("strings.string.empty", ""), ("strings.string.unicode", "Ac\u0327a\u0303o \u6771\u4EAC \U0001F389"), ("strings.string.embedded-nul", "a\0b")];
    internal static readonly (string Id, byte[] Value)[] Bytes = [("strings.bytes.empty", []), ("strings.bytes.embedded-nul", [0, 1, 0, 255]), ("strings.bytes.large", Enumerable.Range(0, 1 << 20).Select(index => (byte)(index * 31L % 251)).ToArray())];

    // A surrogate without its pair has no UTF-8 form.
    internal const string MalformedText = "a\uD800b";

    // The value after a known one. The first match counts, because the minimum of an unsigned type is zero.
    internal static T Follow<T>((string Id, T Value)[] table, T value)
    {
        var index = Array.FindIndex(table, entry => Same(entry.Value, value));
        return index >= 0 ? table[(index + 1) % table.Length].Value : throw new ArgumentException("C# received a value that is not a case");
    }

    // Floats compare by their bits, because C# finds both zeros equal, and every NaN is equal.
    internal static bool Same<T>(T left, T right) => (left, right) switch
    {
        (byte[] first, byte[] second) => first.AsSpan().SequenceEqual(second),
        (float first, float second) => (float.IsNaN(first) && float.IsNaN(second)) || BitConverter.SingleToInt32Bits(first) == BitConverter.SingleToInt32Bits(second),
        (double first, double second) => (double.IsNaN(first) && double.IsNaN(second)) || BitConverter.DoubleToInt64Bits(first) == BitConverter.DoubleToInt64Bits(second),
        _ => Equals(left, right),
    };

    private static (string Id, T Value)[] Integers<T>(string type, T minimum, T maximum) where T : struct => [($"scalars.{type}.minimum", minimum), ($"scalars.{type}.maximum", maximum), ($"scalars.{type}.zero", default)];

    private static (string Id, T Value)[] Floats<T>(string type, T negativeZero, T nan, T infinity, T subnormal, T maximum) => [($"scalars.{type}.negative-zero", negativeZero), ($"scalars.{type}.nan", nan), ($"scalars.{type}.infinity", infinity), ($"scalars.{type}.subnormal", subnormal), ($"scalars.{type}.maximum", maximum)];
}
