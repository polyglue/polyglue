#nullable enable

namespace PolyGlue;

// Receives the words and byte values of a native result while native code keeps them alive, such as a settled async operation or a stream item.
internal unsafe interface PolyGlueReceiver
{
    void Deliver(ulong* words, nint values);
}
