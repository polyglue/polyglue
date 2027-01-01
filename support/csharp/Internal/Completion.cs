#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// The right to finish an async call that a C# object received.
[StructLayout(LayoutKind.Sequential)]
internal readonly record struct Completion(Token Result, Token Execution, nint Operation);
