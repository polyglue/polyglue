#nullable enable

using System;
using System.Collections.Concurrent;

namespace PolyGlue.Internal;

// The digest of each generated module, which the first call compares with the one the app binary was built from.
internal static unsafe class Contracts
{
    private static readonly ConcurrentDictionary<string, string> Unchecked = new();

    internal static void Add(string function, string digest)
    {
        Unchecked[function] = digest;
    }

    internal static void Require()
    {
        foreach (var (function, digest) in Unchecked)
        {
            var check = (delegate* unmanaged[Cdecl]<byte*, PolyGlueStatus>)Library.Function(function);
            PolyGlueStatus status;

            fixed (byte* bytes = Convert.FromHexString(digest))
            {
                status = check(bytes);
            }

            if (status != PolyGlueStatus.Ok)
            {
                throw new PolyGlueException(status, $"The app binary {Binary.File} was built from another version of the IDL. Generate every binding of the app again and rebuild it");
            }

            Unchecked.TryRemove(function, out _);
        }
    }
}
