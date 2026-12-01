#nullable enable

namespace PolyGlue;

internal unsafe delegate T PolyGlueDecoder<T>(ulong* words, nint values);
