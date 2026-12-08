#nullable enable

namespace PolyGlue;

// Work that a native notification makes ready. It runs on the thread pool, never inside the notification.
internal abstract class PolyGlueReady
{
    internal abstract void Run();
}
