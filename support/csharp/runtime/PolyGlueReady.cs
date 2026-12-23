#nullable enable

namespace PolyGlue;

// Work that a native notification makes ready. It runs on the thread pool, never inside the notification.
internal abstract class PolyGlueReady
{
    // Runs inside the notification, before the work is queued.
    internal virtual void Signaled()
    {
    }

    internal abstract void Run();
}
