#nullable enable

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace PolyGlue;

// The words and byte values of one native call, and the references it lends. Disposing it ends the call's leases and releases what it bound.
internal sealed unsafe class PolyGlueCall : PolyGlueReferences, IDisposable
{
    private readonly List<PolyGlueReference> borrowed = new();
    private readonly List<PolyGlueReference> owned = new();
    private readonly List<PolyGlueCancellationLink> links = new();
    private bool disposed;

    internal PolyGlueCall(int inputWidth, bool inputValues, int outputWidth, bool outputValues)
    {
        PolyGlueHost.EnsureReady();

        // A constructor that throws gives the caller no object to dispose, so it releases what it already allocated before the failure leaves.
        try
        {
            Input = (ulong*)NativeMemory.AllocZeroed((nuint)Math.Max(inputWidth, 1), sizeof(ulong));
            Output = (ulong*)NativeMemory.AllocZeroed((nuint)Math.Max(outputWidth, 1), sizeof(ulong));
            InputValues = inputValues ? Values((uint)inputWidth) : 0;
            OutputValues = outputValues ? Values((uint)outputWidth) : 0;
        }
        catch
        {
            Dispose();
            throw;
        }
    }

    internal ulong* Input { get; }

    internal ulong* Output { get; }

    internal nint InputValues { get; }

    internal nint OutputValues { get; }

    // Leases a reference .NET owns until the call ends, so a concurrent dispose cannot release it meanwhile.
    internal PolyGlueToken* Lease(PolyGlueReference reference)
    {
        var token = reference.Enter();
        borrowed.Add(reference);
        return token;
    }

    // Lends a reference .NET keeps, under a lease that ends with the call.
    internal override void Share(PolyGlueReference reference, ulong* words, int offset)
    {
        *(PolyGlueToken*)(words + offset) = *Lease(reference);
    }

    // Lends a reference bound only for this call. It is released when the call ends.
    internal override void Own(PolyGlueReference reference, ulong* words, int offset)
    {
        owned.Add(reference);
        *(PolyGlueToken*)(words + offset) = *reference.Token;
    }

    // Lends a native token that follows a .NET cancellation token until the call ends.
    internal void Link(System.Threading.CancellationToken cancellationToken, ulong* words, int offset)
    {
        var link = new PolyGlueCancellationLink(cancellationToken);
        links.Add(link);
        link.Write(words, offset);
    }

    // Hands the links to an async operation that native code accepted, which keeps them until it settles.
    internal PolyGlueCancellationLink[] TakeLinks()
    {
        var taken = links.ToArray();
        links.Clear();
        return taken;
    }

    public void Dispose()
    {
        if (disposed)
        {
            return;
        }

        disposed = true;
        NativeMemory.Free(Input);
        NativeMemory.Free(Output);

        if (InputValues != 0)
        {
            PolyGlueBridge.ValuesRelease(InputValues);
        }

        if (OutputValues != 0)
        {
            PolyGlueBridge.ValuesRelease(OutputValues);
        }

        foreach (var reference in borrowed)
        {
            reference.DangerousRelease();
        }

        foreach (var reference in owned)
        {
            reference.Dispose();
        }

        foreach (var link in links)
        {
            link.Dispose();
        }
    }

    private static nint Values(uint count)
    {
        var values = PolyGlueBridge.ValuesCreate(count);

        if (values == 0)
        {
            throw new PolyGlueException(PolyGlueStatus.ResourceExhausted);
        }

        return values;
    }
}
