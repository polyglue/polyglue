using System;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// The partner that C# implements for views and shared bytes.
internal sealed class CSharpBufferPartner : BufferPartner
{
    private readonly SemaphoreSlim gate = new(0);
    private PolyGlueData? view;
    private PolyGlueData? stored;

    public uint Checksum(PolyGlueData data)
    {
        view = data;
        return CSharpBytes.Sum(data);
    }

    public bool ReadsOldView()
    {
        var old = view ?? throw new InvalidOperationException("The C# partner has no old view");
        return CSharpRecorder.Failure(() => old.ToArray()) != PolyGlueStatus.StaleHandle;
    }

    public void Advance(PolyGlueData data)
    {
        data.Write(data.ToArray().Select(value => (byte)(value + 1)).ToArray());
    }

    public void Keep(PolyGlueData data)
    {
        Drop();
        stored = data;
    }

    public void KeepSlice(PolyGlueData data, int offset, int length)
    {
        Drop();
        stored = data.Slice(offset, length);
        data.Dispose();
    }

    public PolyGlueData Kept() => stored ?? throw new InvalidOperationException("The C# partner keeps no bytes");

    public void Drop()
    {
        stored?.Dispose();
        stored = null;
    }

    public PolyGlueData Create(int first, int size)
    {
        Keep(CSharpBytes.Create(first, size));
        return Kept();
    }

    public async Task<uint> SumWhenOpenAsync(PolyGlueData data, CancellationToken cancellationToken)
    {
        await gate.WaitAsync(CancellationToken.None);
        var sum = CSharpBytes.Sum(data);
        data.Dispose();
        return sum;
    }

    public void Open()
    {
        gate.Release();
    }
}
