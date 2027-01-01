#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// Bytes that belong to someone else.
[StructLayout(LayoutKind.Sequential)]
internal readonly unsafe struct BytesView(byte* data, ulong size)
{
    internal readonly byte* Data = data;
    internal readonly ulong Size = size;
}
