#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue;

// The four words of a C ABI ticket, in the order the generated glue writes them.
[StructLayout(LayoutKind.Sequential)]
internal struct PolyGlueToken
{
    public ulong FirstOrigin;
    public ulong SecondOrigin;
    public ulong Context;
    public ulong Ticket;
}
