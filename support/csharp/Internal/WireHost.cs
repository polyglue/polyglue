#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// The two functions through which a module reaches the objects of C#.
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct WireHost
{
    internal delegate* unmanaged[Cdecl]<WireRequest*, PolyGlueStatus> Call;
    internal delegate* unmanaged[Cdecl]<nint, void> Destroy;
}
