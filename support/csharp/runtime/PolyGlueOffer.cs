#nullable enable

namespace PolyGlue;

// Offers one item a C# producer yielded to its native stream. NOT_READY means the stream has no demand or room yet, and CANCELLED that its subscriber went away.
internal unsafe delegate uint PolyGlueOffer<T>(PolyGlueToken* producer, T item);
