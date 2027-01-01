using System.Collections;
using System.Collections.Generic;
using System.Linq;

namespace Conformance.CSharp;

// Compares models by their content. Generated records compare their own collections, so only a collection that is itself the value is compared item by item here.
internal static class CSharpModelEquality
{
    internal static bool Same(object? left, object? right) => (left, right) switch
    {
        (string first, string second) => first == second,
        (IReadOnlySet<string> first, IReadOnlySet<string> second) => first.SetEquals(second),
        (IReadOnlyDictionary<string, int> first, IReadOnlyDictionary<string, int> second) => SameEntries(first, second),
        (IReadOnlyDictionary<string, int[]> first, IReadOnlyDictionary<string, int[]> second) => SameEntries(first, second),
        (IEnumerable first, IEnumerable second) => first.Cast<object?>().SequenceEqual(second.Cast<object?>(), EqualityComparer<object?>.Create(Same)),
        _ => Equals(left, right),
    };

    private static bool SameEntries<T>(IReadOnlyDictionary<string, T> left, IReadOnlyDictionary<string, T> right) => left.Count == right.Count && left.All(entry => right.TryGetValue(entry.Key, out var value) && Same(entry.Value, value));
}
