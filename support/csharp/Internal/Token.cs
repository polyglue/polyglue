#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// The name of an object of the runtime. A copy names the same object and never owns it.
[StructLayout(LayoutKind.Sequential)]
internal readonly record struct Token(ulong First, ulong Second, ulong Context, ulong Number)
{
    internal bool IsEmpty => this == default;
}
