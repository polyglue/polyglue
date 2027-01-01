#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// A C# object that becomes an owner of a module, as polyglue/wire.h declares it.
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct WireObject
{
    internal WireHost* Host;
    internal nint Object;
    internal Token Attachment;
    internal Token Owner;
    internal nint Details;
}
