#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue;

// A C# implementation bound to native code. Its GCHandle is the key native code calls it with, until native code destroys the provider.
internal sealed class PolyGlueProvider
{
    private PolyGlueProvider(object implementation, PolyGlueDispatcher dispatcher)
    {
        Implementation = implementation;
        Dispatcher = dispatcher;
    }

    internal object Implementation { get; }

    internal PolyGlueDispatcher Dispatcher { get; }

    internal static nint Allocate(object implementation, PolyGlueDispatcher dispatcher)
    {
        PolyGlueHost.EnsureReady();
        return GCHandle.ToIntPtr(GCHandle.Alloc(new PolyGlueProvider(implementation, dispatcher)));
    }
}
