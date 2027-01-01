#nullable enable

namespace PolyGlue.Internal;

// Shared bytes that a call lends as a view: the place of its address in the block of the arguments, and whether the call writes them.
internal readonly record struct View(int Position, Token Data, bool Writable);
