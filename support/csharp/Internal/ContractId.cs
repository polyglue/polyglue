#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// The digest of an interface in the IDL.
[StructLayout(LayoutKind.Sequential)]
internal readonly record struct ContractId(ulong First, ulong Second, ulong Third, ulong Fourth);
