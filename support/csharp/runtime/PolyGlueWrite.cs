#nullable enable

namespace PolyGlue;

// Writes the result of a C# implementation's task as words and byte values native code reads.
internal unsafe delegate void PolyGlueWrite<T>(T value, ulong* output, nint outputValues);
