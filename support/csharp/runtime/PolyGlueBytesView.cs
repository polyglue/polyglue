#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue;

// The C ABI byte view: a pointer and a 64-bit size.
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct PolyGlueBytesView
{
    public byte* Data;
    public ulong Size;
}
