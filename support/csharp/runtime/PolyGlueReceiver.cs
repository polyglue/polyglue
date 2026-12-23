#nullable enable

using System;

namespace PolyGlue;

// Receives the words and byte values of a native result while native code keeps them alive, such as a settled async operation or a stream item.
internal unsafe interface PolyGlueReceiver
{
    // Why the last result could not be read. Native code only carries a status, so the caller throws this exception instead.
    Exception? Failure { get; set; }

    void Deliver(ulong* words, nint values);
}
