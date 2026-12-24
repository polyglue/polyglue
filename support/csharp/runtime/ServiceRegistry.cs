#nullable enable

namespace PolyGlue;

// One process-wide instance per interface, shared with every other language. The last set wins, and a call made while the slot is empty fails with MissingService.
public static class ServiceRegistry
{
    public static void Set<T>(T implementation) where T : class, PolyGlueImplementable
    {
        System.ArgumentNullException.ThrowIfNull(implementation);
        Service<T>().Set(implementation);
    }

    public static T Get<T>() where T : class
    {
        return Service<T>().Get();
    }

    public static void Clear<T>() where T : class
    {
        Service<T>().Clear();
    }

    public static bool Contains<T>() where T : class
    {
        return Service<T>().Contains();
    }

    // Tells every observer of the slot that the implementation changed its state.
    public static void Notify<T>() where T : class
    {
        Service<T>().Notify();
    }

    // Runs the listener once at once, and again after every set, clear and notify of the slot, on the thread that made the change. Dispose the result to stop.
    public static ServiceChanges Observe<T>(System.Action listener) where T : class
    {
        System.ArgumentNullException.ThrowIfNull(listener);
        return Service<T>().Observe(listener);
    }

    // Detaches C# from the process runtime: clears the services C# set, ends its observations and waits until native code released every C# object it holds. Services that other languages set keep working. It fails with DrainPending when native code still holds an object after the timeout, and another call goes on waiting. The references C# still holds fail with ClosedAttachment, and the next use attaches C# again.
    public static void Close(System.TimeSpan timeout)
    {
        System.ArgumentOutOfRangeException.ThrowIfLessThan(timeout, System.TimeSpan.Zero);
        PolyGlueHost.EnsureReady();
        PolyGlueException.Check(PolyGlueBridge.Detach((ulong)timeout.TotalMilliseconds));
    }

    private static PolyGlueService<T> Service<T>() where T : class
    {
        return PolyGlueSlot<T>.Service ?? throw new PolyGlueException(PolyGlueStatus.InvalidArgument);
    }
}
