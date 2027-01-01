#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// Names one interface and its version.
[StructLayout(LayoutKind.Sequential)]
internal struct ServiceKey
{
    internal BytesView Identity;
    internal ContractId Contract;
    internal uint TableSize;
}
