#nullable enable

namespace PolyGlue;

// Decides what happens to the references of a value while its codec writes them: a call lends them until it ends, and a transfer hands them to native code.
internal abstract unsafe class PolyGlueReferences
{
    // Writes a reference that C# keeps.
    internal abstract void Share(PolyGlueReference reference, ulong* words, int offset);

    // Writes a reference made for this value, which nothing else in C# holds.
    internal abstract void Own(PolyGlueReference reference, ulong* words, int offset);
}
