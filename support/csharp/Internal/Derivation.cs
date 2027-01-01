#nullable enable

namespace PolyGlue.Internal;

// An interface that extends another one, seen from its base.
internal abstract class Derivation<TBase>(int depth) where TBase : class
{
    internal int Depth { get; } = depth;

    // The object as the derived interface, or null when it does not have it.
    internal abstract TBase? Open(Ticket ticket);
    internal abstract Ticket? Implement(TBase value);
}
