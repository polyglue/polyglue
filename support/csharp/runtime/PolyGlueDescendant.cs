#nullable enable

using System;

namespace PolyGlue;

// One interface derived from a base, as its module registers it: how deep it is, how to wrap a received reference whose provider advertises it, and how to bind a C# object that implements it.
internal sealed class PolyGlueDescendant
{
    internal PolyGlueDescendant(int depth, Func<PolyGlueOwner, object?> wrap, Func<object, PolyGlueOwner?> bind)
    {
        Depth = depth;
        Wrap = wrap;
        Bind = bind;
    }

    internal int Depth { get; }

    internal Func<PolyGlueOwner, object?> Wrap { get; }

    internal Func<object, PolyGlueOwner?> Bind { get; }
}
