#nullable enable

namespace PolyGlue;

// Calls one operation of a C# implementation with the words native code wrote, and writes its result words.
internal abstract unsafe class PolyGlueDispatcher
{
    internal abstract PolyGlueStatus Dispatch(object implementation, uint operation, ulong* input, nint inputValues, ulong* output, nint outputValues);

    // Starts one async operation of a C# implementation. The job ends native work once the implementation's task finishes.
    internal abstract void Start(object implementation, uint operation, ulong* input, nint inputValues, PolyGlueJob job);
}
