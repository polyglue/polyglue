#nullable enable

using System;
using PolyGlue.Internal;

namespace PolyGlue;

// One process-wide instance per interface, shared with every other language. The last set wins, and a call made while the slot is empty fails with MissingService.
public static unsafe class ServiceRegistry
{
    public static void Set<T>(T implementation) where T : class
    {
        ArgumentNullException.ThrowIfNull(implementation);
        var service = Interface<T>.Type;

        if (Proxy.Find(implementation) is { } kept)
        {
            Set(service.Key, kept);
            return;
        }

        using var ticket = service.Implement(implementation);
        Set(service.Key, ticket);
    }

    public static T Get<T>() where T : class
    {
        var service = Interface<T>.Type;
        Token owner = default;
        Failure.Require(Native.ServiceGet(service.Key, &owner, null));
        var ticket = new Ticket(owner, TicketKind.Provider);

        // Asking an empty slot for its most derived interface would create the implementation before the first call.
        return Contains<T>() ? service.Open(ticket) : service.Wrap(ticket);
    }

    public static void Clear<T>() where T : class
    {
        Failure.Require(Native.ServiceClear(Interface<T>.Type.Key, null));
    }

    public static bool Contains<T>() where T : class
    {
        byte present = 0;
        Failure.Require(Native.ServiceContains(Interface<T>.Type.Key, &present, null));
        return present != 0;
    }

    // Detaches C# from the process runtime: clears the services C# set and waits until native code released every C# object it holds. Services that other languages set keep working. It fails with DrainPending when native code still holds an object after the timeout, and another call goes on waiting. The references C# still holds fail with ClosedAttachment, and the next use attaches C# again.
    public static void Close(TimeSpan timeout)
    {
        ArgumentOutOfRangeException.ThrowIfLessThan(timeout, TimeSpan.Zero);
        Attachment.Close(timeout);
    }

    private static void Set(ServiceKey key, Ticket ticket)
    {
        var token = ticket.Enter();
        var status = Native.ServiceSet(key, token, null);
        ticket.Exit();
        Failure.Require(status);
    }
}
