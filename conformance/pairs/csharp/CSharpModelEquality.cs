using System.Collections;
using System.Collections.Generic;
using System.Linq;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// Compares models by their content. A C# record compares its collections by reference, so the records that hold one are compared field by field here.
internal static class CSharpModelEquality
{
    internal static bool Same(object? left, object? right) => (left, right) switch
    {
        (string first, string second) => first == second,
        (IReadOnlySet<string> first, IReadOnlySet<string> second) => first.SetEquals(second),
        (IReadOnlyDictionary<string, int> first, IReadOnlyDictionary<string, int> second) => SameEntries(first, second),
        (IReadOnlyDictionary<string, int[]> first, IReadOnlyDictionary<string, int[]> second) => SameEntries(first, second),
        (BuyerPage first, BuyerPage second) => first.Next == second.Next && Same(first.Items, second.Items),
        (Order first, Order second) => SameFields(first, second) && SameCollections(first, second),
        (PolyGlueResult<BuyerPage, string> first, PolyGlueResult<BuyerPage, string> second) => first.IsSuccess == second.IsSuccess && (first.IsSuccess ? Same(first.Value, second.Value) : first.Error == second.Error),
        (IEnumerable first, IEnumerable second) => first.Cast<object?>().SequenceEqual(second.Cast<object?>(), EqualityComparer<object?>.Create(Same)),
        _ => Equals(left, right),
    };

    private static bool SameEntries<T>(IReadOnlyDictionary<string, T> left, IReadOnlyDictionary<string, T> right) => left.Count == right.Count && left.All(entry => right.TryGetValue(entry.Key, out var value) && Same(entry.Value, value));

    private static bool SameFields(Order left, Order right) => left.Buyer == right.Buyer && left.Payment == right.Payment && left.Copies == right.Copies && left.Note == right.Note && left.Limit == right.Limit;

    private static bool SameCollections(Order left, Order right) => Same(left.Counts, right.Counts) && Same(left.Names, right.Names) && Same(left.Rows, right.Rows) && Same(left.Tags, right.Tags) && Same(left.Prices, right.Prices) && Same(left.Groups, right.Groups) && Same(left.Page, right.Page);
}
