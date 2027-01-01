#nullable enable

namespace PolyGlue.Internal;

// A function of the runtime that takes the block of one value.
internal unsafe delegate PolyGlueStatus BlockSender(BytesView* block, ulong size, nint* details);
