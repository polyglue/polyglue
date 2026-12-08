#nullable enable

using System.Runtime.InteropServices;
using System.Threading.Tasks;

namespace PolyGlue;

// One wait for a stream event. Native code retires the watch once, when an event is ready or the subscription goes away, and the reader then takes again.
internal sealed class PolyGlueStreamWait : PolyGlueReady
{
    private readonly TaskCompletionSource completion = new(TaskCreationOptions.RunContinuationsAsynchronously);

    internal PolyGlueStreamWait()
    {
        Key = GCHandle.ToIntPtr(GCHandle.Alloc(this));
    }

    internal nint Key { get; }

    internal Task Task => completion.Task;

    internal override void Run()
    {
        GCHandle.FromIntPtr(Key).Free();
        completion.SetResult();
    }

    // Native code never accepted the watch, so it never retires it.
    internal void Abandon()
    {
        GCHandle.FromIntPtr(Key).Free();
    }
}
