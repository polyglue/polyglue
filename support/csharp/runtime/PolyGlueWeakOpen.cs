#nullable enable

namespace PolyGlue;

// Opens the owner token a weak reference upgraded to as the interface it names.
internal unsafe delegate T PolyGlueWeakOpen<T>(ulong* words, int offset);
