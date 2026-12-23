#nullable enable

using System;
using System.Collections.Generic;

namespace PolyGlue;

// The references of one result a C# implementation hands to native code. Native code owns them once the whole result is written and committed. Disposing an uncommitted transfer releases them, so a result that fails halfway leaves nothing behind.
internal sealed unsafe class PolyGlueTransfer : PolyGlueReferences, IDisposable
{
    private readonly List<PolyGlueReference> references = [];

    internal override void Share(PolyGlueReference reference, ulong* words, int offset)
    {
        Own(reference.Retained(), words, offset);
    }

    internal override void Own(PolyGlueReference reference, ulong* words, int offset)
    {
        references.Add(reference);
        *(PolyGlueToken*)(words + offset) = *reference.Token;
    }

    internal void Commit()
    {
        foreach (var reference in references)
        {
            reference.Forget();
        }

        references.Clear();
    }

    public void Dispose()
    {
        foreach (var reference in references)
        {
            reference.Dispose();
        }
    }
}
