#nullable enable

using System;
using System.Collections.Generic;
using System.Numerics;

namespace PolyGlue;

// Compares floats by the rule every language shares: all NaN values are equal, and +0 differs from -0.
internal sealed class PolyGlueFloatComparer<T> : IEqualityComparer<T> where T : struct, IFloatingPointIeee754<T>
{
    internal static readonly PolyGlueFloatComparer<T> Instance = new();

    public bool Equals(T left, T right)
    {
        return T.IsNaN(left) ? T.IsNaN(right) : left == right && T.IsNegative(left) == T.IsNegative(right);
    }

    public int GetHashCode(T value)
    {
        return T.IsNaN(value) ? T.NaN.GetHashCode() : HashCode.Combine(value, T.IsNegative(value));
    }
}
