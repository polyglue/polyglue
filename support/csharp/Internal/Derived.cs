#nullable enable

namespace PolyGlue.Internal;

// The derived interface as its base sees it.
internal sealed class Derived<TBase, TDerived>(int depth) : Derivation<TBase>(depth) where TBase : class where TDerived : class, TBase
{
    internal override TBase? Open(Ticket ticket)
    {
        var derived = Interface<TDerived>.Type;
        return derived.Supports(ticket) ? derived.Wrap(ticket) : null;
    }

    internal override Ticket? Implement(TBase value)
    {
        var derived = Interface<TDerived>.Type;
        return derived.Implements && value is TDerived implementation ? derived.Implement(implementation) : null;
    }
}
