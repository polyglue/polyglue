#nullable enable

namespace PolyGlue;

// A value that already holds a native reference: a proxy or a call-only class of any module. Passing it lends or stores that reference instead of binding a new provider.
internal interface PolyGlueHeld
{
    PolyGlueOwner Owner { get; }
}
