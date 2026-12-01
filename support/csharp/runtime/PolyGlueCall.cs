#nullable enable

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace PolyGlue;

// The words and byte values of one native call, and the references it lends. Disposing it ends the call's leases and releases what it bound.
internal sealed unsafe class PolyGlueCall : IDisposable
{
    private readonly List<PolyGlueOwner> borrowed = new();
    private readonly List<PolyGlueOwner> owned = new();
    private bool disposed;

    internal PolyGlueCall(int inputWidth, bool inputValues, int outputWidth, bool outputValues)
    {
        PolyGlueHost.EnsureReady();
        Input = (ulong*)NativeMemory.AllocZeroed((nuint)Math.Max(inputWidth, 1), sizeof(ulong));
        Output = (ulong*)NativeMemory.AllocZeroed((nuint)Math.Max(outputWidth, 1), sizeof(ulong));
        InputValues = inputValues ? Values((uint)inputWidth) : 0;
        OutputValues = outputValues ? Values((uint)outputWidth) : 0;
    }

    internal ulong* Input { get; }

    internal ulong* Output { get; }

    internal nint InputValues { get; }

    internal nint OutputValues { get; }

    // Leases a reference .NET owns until the call ends, so a concurrent dispose cannot release it meanwhile.
    internal PolyGlueToken* Lease(PolyGlueOwner owner)
    {
        var added = false;
        owner.DangerousAddRef(ref added);
        borrowed.Add(owner);
        return owner.Token;
    }

    // Lends a reference .NET already owns for the call.
    internal void Borrow(PolyGlueOwner owner, ulong* words, int offset)
    {
        *(PolyGlueToken*)(words + offset) = *Lease(owner);
    }

    // Lends a reference bound only for this call. It is released when the call ends.
    internal void Own(PolyGlueOwner owner, ulong* words, int offset)
    {
        owned.Add(owner);
        owner.Write(words, offset);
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

        foreach (var owner in borrowed)
        {
            owner.DangerousRelease();
        }

        foreach (var owner in owned)
        {
            owner.Dispose();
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
