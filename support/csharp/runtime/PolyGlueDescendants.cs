#nullable enable

using System.Collections.Concurrent;
using System.Collections.Immutable;

namespace PolyGlue;

// The derived interfaces of every base, which each generated module registers when the assembly loads. A reference received as a base becomes the most derived interface its provider advertises, and a C# object passed as a base binds as the most derived interface it implements, even when another module declares that interface.
internal static class PolyGlueDescendants
{
    private static readonly ConcurrentDictionary<string, ImmutableArray<PolyGlueDescendant>> registered = new();

    // Keeps the descendants of a base deepest first, so the first match is the most derived one.
    internal static void Register(string baseIdentity, PolyGlueDescendant descendant)
    {
        registered.AddOrUpdate(baseIdentity, _ => ImmutableArray.Create(descendant), (_, known) => known.Add(descendant).Sort((left, right) => right.Depth.CompareTo(left.Depth)));
    }

    internal static object? Wrap(string baseIdentity, PolyGlueOwner owner)
    {
        if (!registered.TryGetValue(baseIdentity, out var descendants))
        {
            return null;
        }

        foreach (var descendant in descendants)
        {
            var wrapped = descendant.Wrap(owner);

            if (wrapped is not null)
            {
                return wrapped;
            }
        }

        return null;
    }

    internal static PolyGlueOwner? Bind(string baseIdentity, object value)
    {
        if (!registered.TryGetValue(baseIdentity, out var descendants))
        {
            return null;
        }

        foreach (var descendant in descendants)
        {
            var owner = descendant.Bind(value);

            if (owner is not null)
            {
                return owner;
            }
        }

        return null;
    }
}
