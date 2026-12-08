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

    private static PolyGlueService<T> Service<T>() where T : class
    {
        return PolyGlueServices.Find<T>() ?? throw new PolyGlueException(PolyGlueStatus.InvalidArgument);
    }
}
