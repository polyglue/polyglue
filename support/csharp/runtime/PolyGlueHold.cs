#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue;

// C# holds every ticket it keeps, so a call through one fails with ClosedAttachment once C# closes. A ticket that native code takes over stays without a holder.
internal static unsafe class PolyGlueHold
{
    // Returns the reference after marking its ticket. A reference that C# cannot hold is disposed.
    internal static T Take<T>(T reference) where T : SafeHandle
    {
        var status = PolyGlueBridge.Hold((PolyGlueToken*)reference.DangerousGetHandle());

        if (status == (uint)PolyGlueStatus.Ok)
        {
            return reference;
        }

        reference.Dispose();
        throw PolyGlueException.From(status);
    }
}
