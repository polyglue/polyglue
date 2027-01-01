#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// Tells the runtime which threads belong to C#.
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct Executor
{
    internal uint AbiVersion;
    internal uint Size;
    internal nint Cookie;
    internal delegate* unmanaged[Cdecl]<nint, byte> IsCurrent;
    internal delegate* unmanaged[Cdecl]<nint, void> Destroy;
}
