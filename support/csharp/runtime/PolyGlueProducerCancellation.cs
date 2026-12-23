#nullable enable

using System.Runtime.InteropServices;
using System.Threading;

namespace PolyGlue;

// Follows the reader of one stream a C# implementation produces. Its token is cancelled when the reader leaves, even while the iterator waits for its own source.
internal sealed unsafe class PolyGlueProducerCancellation : PolyGlueReady
{
    private readonly CancellationTokenSource source = new();
    private volatile bool requested;

    internal PolyGlueProducerCancellation(PolyGlueToken* producer)
    {
        var handle = GCHandle.ToIntPtr(GCHandle.Alloc(this));
        var status = PolyGlueBridge.StreamProducerCancelWatch(producer, handle);

        // A failed watch never took the handle, so it is freed here. Otherwise native code frees it when the reader leaves or the stream ends.
        if (status != (uint)PolyGlueStatus.Ok)
        {
            GCHandle.FromIntPtr(handle).Free();
            throw PolyGlueException.From(status);
        }
    }

    internal bool Requested => requested;

    internal CancellationToken Token => source.Token;

    // Native code signals this before it wakes the producer, so a producer woken by the same cancellation already sees it.
    internal override void Signaled()
    {
        requested = true;
    }

    internal override void Run()
    {
        source.Cancel();
    }
}
