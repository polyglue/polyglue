namespace PolyGlue;

// Writes one packed element at word offset 0 of its own words and byte values.
internal unsafe delegate void PolyGlueElementWriter<T>(T item, ulong* words, nint values);
