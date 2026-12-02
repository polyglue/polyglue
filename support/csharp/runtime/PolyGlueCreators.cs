#nullable enable

using System;
using System.Collections.Concurrent;

namespace PolyGlue;

// The C# implementations the IDL names, keyed by service identity. Generated module initializers fill it before any code of the assembly runs, and native code creates one the first time its service slot is found empty.
internal static class PolyGlueCreators
{
    private static readonly ConcurrentDictionary<string, (string Implementation, Action Create)> Entries = new();

    internal static void Declare(string service, string implementation, Action create)
    {
        Entries[service] = (implementation, create);
    }

    internal static (PolyGlueStatus Status, string Message) Create(string service)
    {
        if (!Entries.TryGetValue(service, out var entry))
        {
            return (PolyGlueStatus.MissingService, $"No C# class is declared for {service} in this app, so compile the generated C# of its module into the app or set the service in its slot");
        }

        try
        {
            entry.Create();
            return (PolyGlueStatus.Ok, string.Empty);
        }
        catch (Exception error)
        {
            return (PolyGlueStatus.ProviderFailed, $"Creating {entry.Implementation} for {service} failed: {error.Message}");
        }
    }
}
