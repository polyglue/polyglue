#nullable enable

using System;
using System.Collections.Generic;

namespace PolyGlue;

// Compares lists, arrays and bytes by their items in order.
internal sealed class PolyGlueListComparer<T>(IEqualityComparer<T> items) : IEqualityComparer<IReadOnlyList<T>?>
{
    public bool Equals(IReadOnlyList<T>? left, IReadOnlyList<T>? right)
    {
        if (ReferenceEquals(left, right))
        {
            return true;
        }

        if (left is null || right is null || left.Count != right.Count)
        {
            return false;
        }

        for (var at = 0; at < left.Count; at++)
        {
            if (!items.Equals(left[at], right[at]))
            {
                return false;
            }
        }

        return true;
    }

    public int GetHashCode(IReadOnlyList<T> value)
    {
        var hash = new HashCode();

        foreach (var item in value)
        {
            hash.Add(item, items);
        }

        return hash.ToHashCode();
    }
}
