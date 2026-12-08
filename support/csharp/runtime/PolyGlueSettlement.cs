#nullable enable

namespace PolyGlue;

// An async operation .NET started and watches until it settles. It runs when the operation settled.
internal abstract unsafe class PolyGlueSettlement : PolyGlueReady
{
    internal abstract void Deliver(ulong* words, nint values);
}
