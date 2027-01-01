#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// A call the runtime makes once.
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct Notification
{
    internal nint Data;
    internal delegate* unmanaged[Cdecl]<nint, void> Notify;
    internal delegate* unmanaged[Cdecl]<nint, void> Destroy;
}
