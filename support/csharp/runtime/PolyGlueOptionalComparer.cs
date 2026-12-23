#nullable enable

using System.Collections.Generic;

namespace PolyGlue;

// Compares optional values of a struct type by presence, then by the comparer of the value.
internal sealed class PolyGlueOptionalComparer<T>(IEqualityComparer<T> values) : IEqualityComparer<T?> where T : struct
{
    public bool Equals(T? left, T? right)
    {
        return left is { } first && right is { } second ? values.Equals(first, second) : left.HasValue == right.HasValue;
    }

    public int GetHashCode(T? value)
    {
        return value is { } present ? values.GetHashCode(present) : 0;
    }
}
