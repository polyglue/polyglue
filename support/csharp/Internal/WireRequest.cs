#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// One call of a module to a C# object, as polyglue/wire.h declares it.
[StructLayout(LayoutKind.Sequential)]
internal struct WireRequest
{
    internal nint Object;
    internal uint Method;
    internal BytesView Arguments;
    internal nint Reply;
    internal Completion Completion;
    internal nint Details;
}
