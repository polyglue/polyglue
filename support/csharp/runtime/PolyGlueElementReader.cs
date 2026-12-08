namespace PolyGlue;

// Reads one packed element from word offset 0 of its own words and byte values.
internal unsafe delegate T PolyGlueElementReader<T>(ulong* words, nint values);
