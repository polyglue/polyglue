#nullable enable

namespace PolyGlue;

// Takes the next event of a subscription through the generated glue of its item type, which hands an item to the receiver that state names.
internal unsafe delegate uint PolyGlueStreamTake(PolyGlueToken* subscription, nint state, uint* kind, uint* terminal, nint* details);
