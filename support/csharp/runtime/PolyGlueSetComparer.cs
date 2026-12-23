#nullable enable

using System;
using System.Collections.Generic;

namespace PolyGlue;

// Compares sets by their members regardless of order.
internal sealed class PolyGlueSetComparer<T> : IEqualityComparer<IReadOnlySet<T>?>
{
    public bool Equals(IReadOnlySet<T>? left, IReadOnlySet<T>? right)
    {
        return ReferenceEquals(left, right) || (left is not null && right is not null && left.Count == right.Count && left.SetEquals(right));
    }

    public int GetHashCode(IReadOnlySet<T> value)
    {
        var hash = value.Count;

        foreach (var item in value)
        {
            hash = unchecked(hash + HashCode.Combine(item));
        }

        return hash;
    }
}
