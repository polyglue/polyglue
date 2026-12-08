#nullable enable

namespace PolyGlue;

// The service slot of one generated interface. The module that declares the interface registers it before any code of the assembly runs.
internal static class PolyGlueSlot<T> where T : class
{
    internal static PolyGlueService<T>? Service { get; set; }
}
