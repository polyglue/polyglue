#nullable enable

namespace PolyGlue;

// An async operation .NET started and watches until it settles.
internal abstract unsafe class PolyGlueSettlement
{
    internal abstract void Settle();

    internal abstract void Deliver(ulong* words, nint values);
}
