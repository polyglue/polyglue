#nullable enable

using System;
using System.Collections.Generic;

namespace PolyGlue;

// Compares maps by their keys and the values of those keys regardless of order.
internal sealed class PolyGlueMapComparer<TKey, TValue>(IEqualityComparer<TValue> values) : IEqualityComparer<IReadOnlyDictionary<TKey, TValue>?> where TKey : notnull
{
    public bool Equals(IReadOnlyDictionary<TKey, TValue>? left, IReadOnlyDictionary<TKey, TValue>? right)
    {
        if (ReferenceEquals(left, right))
        {
            return true;
        }

        if (left is null || right is null || left.Count != right.Count)
        {
            return false;
        }

        foreach (var (key, value) in left)
        {
            if (!right.TryGetValue(key, out var other) || !values.Equals(value, other))
            {
                return false;
            }
        }

        return true;
    }

    public int GetHashCode(IReadOnlyDictionary<TKey, TValue> value)
    {
        var hash = value.Count;

        foreach (var (key, item) in value)
        {
            hash = unchecked(hash + HashCode.Combine(key, item is null ? 0 : values.GetHashCode(item)));
        }

        return hash;
    }
}
