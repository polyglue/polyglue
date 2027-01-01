#nullable enable

using System;
using System.Collections.Generic;

namespace PolyGlue.Internal;

// Compares the values of records by content where .NET compares a collection by reference or treats +0 as -0. All NaN values are equal.
internal static class Structural
{
    internal static bool Same(double left, double right) => left.Equals(right) && double.IsNegative(left) == double.IsNegative(right) || double.IsNaN(left) && double.IsNaN(right);
    internal static bool Same(float left, float right) => Same((double)left, (double)right);
    internal static bool Same(double? left, double? right) => left is { } first && right is { } second ? Same(first, second) : left.HasValue == right.HasValue;
    internal static bool Same(float? left, float? right) => Same((double?)left, (double?)right);
    internal static bool Same<T>(IReadOnlyList<T>? left, IReadOnlyList<T>? right) => Same(left, right, EqualityComparer<T>.Default.Equals);
    internal static bool Same<TKey, TValue>(IReadOnlyDictionary<TKey, TValue>? left, IReadOnlyDictionary<TKey, TValue>? right) => Same(left, right, EqualityComparer<TValue>.Default.Equals);
    internal static bool Same<T>(IReadOnlySet<T>? left, IReadOnlySet<T>? right) => ReferenceEquals(left, right) || left is not null && right is not null && left.SetEquals(right);

    internal static bool Same<T>(IReadOnlyList<T>? left, IReadOnlyList<T>? right, Func<T, T, bool> same)
    {
        if (ReferenceEquals(left, right))
        {
            return true;
        }

        if (left is null || right is null || left.Count != right.Count)
        {
            return false;
        }

        for (var index = 0; index < left.Count; index++)
        {
            if (!same(left[index], right[index]))
            {
                return false;
            }
        }

        return true;
    }

    internal static bool Same<TKey, TValue>(IReadOnlyDictionary<TKey, TValue>? left, IReadOnlyDictionary<TKey, TValue>? right, Func<TValue, TValue, bool> same)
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
            if (!right.TryGetValue(key, out var other) || !same(value, other))
            {
                return false;
            }
        }

        return true;
    }

    internal static bool Same<TSuccess, TFailure>(PolyGlueResult<TSuccess, TFailure>? left, PolyGlueResult<TSuccess, TFailure>? right, Func<TSuccess, TSuccess, bool> sameValue, Func<TFailure, TFailure, bool> sameError)
    {
        if (left is null || right is null || left.IsSuccess != right.IsSuccess)
        {
            return ReferenceEquals(left, right);
        }

        return left.IsSuccess ? sameValue(left.Value, right.Value) : sameError(left.Error, right.Error);
    }

    internal static int Hash(double value) => double.IsNaN(value) ? 0 : value.GetHashCode();
    internal static int Hash(float value) => Hash((double)value);
    internal static int Hash(double? value) => value is { } present ? Hash(present) : 0;
    internal static int Hash(float? value) => Hash((double?)value);
    internal static int Hash<T>(IReadOnlyList<T>? value) => Hash(value, static item => item?.GetHashCode() ?? 0);
    internal static int Hash<TKey, TValue>(IReadOnlyDictionary<TKey, TValue>? value) where TKey : notnull => Hash(value, static item => item?.GetHashCode() ?? 0);

    internal static int Hash<T>(IReadOnlySet<T>? value)
    {
        var hash = value?.Count ?? 0;

        foreach (var item in value ?? new HashSet<T>())
        {
            hash = unchecked(hash + item!.GetHashCode());
        }

        return hash;
    }

    internal static int Hash<T>(IReadOnlyList<T>? value, Func<T, int> hashOf)
    {
        var hash = new HashCode();

        foreach (var item in value ?? [])
        {
            hash.Add(hashOf(item));
        }

        return hash.ToHashCode();
    }

    // The order of a map or a set never changes its hash.
    internal static int Hash<TKey, TValue>(IReadOnlyDictionary<TKey, TValue>? value, Func<TValue, int> hashOf) where TKey : notnull
    {
        var hash = value?.Count ?? 0;

        foreach (var (key, item) in value ?? new Dictionary<TKey, TValue>())
        {
            hash = unchecked(hash + HashCode.Combine(key, hashOf(item)));
        }

        return hash;
    }

    internal static int Hash<TSuccess, TFailure>(PolyGlueResult<TSuccess, TFailure>? value, Func<TSuccess, int> hashValue, Func<TFailure, int> hashError)
    {
        return value is null ? 0 : value.IsSuccess ? hashValue(value.Value) : hashError(value.Error);
    }
}
