#nullable enable

namespace PolyGlue;

internal unsafe delegate uint PolyGlueTake(PolyGlueToken* pending, nint state, nint* details);
