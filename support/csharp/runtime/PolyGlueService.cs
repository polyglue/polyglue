#nullable enable

namespace PolyGlue;

// The service slot of one generated interface.
internal abstract class PolyGlueService<T> where T : class
{
    internal virtual void Set(T implementation)
    {
        throw new PolyGlueException(PolyGlueStatus.UnsupportedCapability);
    }

    internal abstract T Get();

    internal abstract void Clear();

    internal abstract bool Contains();

    internal abstract void Notify();

    internal abstract ServiceChanges Observe(System.Action listener);
}
