using System;
using System.Linq;
using PolyGlue;

namespace Conformance.CSharp;

// Bytes that count up from the first one, and their sum.
internal static class CSharpBytes
{
    internal static byte[] Range(int first, int size) => Enumerable.Range(first, size).Select(value => (byte)value).ToArray();

    internal static PolyGlueData Create(int first, int size)
    {
        var data = PolyGlueData.Allocate(size);
        data.Write(Range(first, size));
        return data;
    }

    internal static bool Are(PolyGlueData data, int first, int size) => data.ToArray().AsSpan().SequenceEqual(Range(first, size));

    internal static uint Sum(PolyGlueData data) => data.ToArray().Aggregate(0u, (sum, value) => sum + value);
}
