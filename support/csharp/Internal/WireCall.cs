#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// One call into a module, as polyglue/wire.h declares it.
[StructLayout(LayoutKind.Sequential)]
internal struct WireCall
{
    internal Token Self;
    internal BytesView Arguments;
    internal BytesView Result;
    internal Token Owner;
    internal nint Details;
}
