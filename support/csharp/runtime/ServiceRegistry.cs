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

    private static PolyGlueService<T> Service<T>() where T : class
    {
        return PolyGlueServices.Find<T>() ?? throw new PolyGlueException(PolyGlueStatus.InvalidArgument);
    }
}
