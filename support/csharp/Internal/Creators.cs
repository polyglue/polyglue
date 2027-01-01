#nullable enable

using System;
using System.Collections.Concurrent;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

namespace PolyGlue.Internal;

// The C# classes that the IDL names. Native code creates one when a call finds its service slot empty.
internal static unsafe class Creators
{
    private const uint CSharp = 8;
    private static readonly ConcurrentDictionary<string, Action> Known = new();
    private static volatile bool bound;

    // Tells the runtime once how to create a C# class.
    internal static void Bind()
    {
        if (bound)
        {
            return;
        }

        Failure.Require(Native.ServiceBindCreator(CSharp, 0, &Create, null));
        bound = true;
    }

    internal static void Add(string service, Action create)
    {
        Known[service] = create;
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static PolyGlueStatus Create(nint host, ServiceKey key, BytesView implementation, nint* details)
    {
        try
        {
            Create(Text(key.Identity), Text(implementation));
            return PolyGlueStatus.Ok;
        }
        catch (Exception error)
        {
            return Failure.Publish(error, details);
        }
    }

    private static void Create(string service, string implementation)
    {
        if (!Known.TryGetValue(service, out var create))
        {
            throw new PolyGlueException(PolyGlueStatus.MissingService, $"No C# class is declared for {service} in this app, so compile the generated C# of its module into the app or set the service in its slot");
        }

        try
        {
            create();
        }
        catch (Exception error)
        {
            throw new PolyGlueException(PolyGlueStatus.ProviderFailed, $"Creating {implementation} for {service} failed: {error.Message}");
        }
    }

    private static string Text(BytesView view)
    {
        return Encoding.UTF8.GetString(view.Data, (int)view.Size);
    }
}
