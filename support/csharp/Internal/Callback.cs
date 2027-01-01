#nullable enable

using System;
using System.Runtime.CompilerServices;

namespace PolyGlue.Internal;

// How a delegate of the IDL crosses: the function that gives a C# one to native code, the delegate that calls a native one, and how native code calls a C# one.
internal sealed class Callback<T>(string implement, Func<Ticket, T> open, Action<T, Request> call) where T : Delegate
{
    // The delegates that native code gave C#, which go back as they came.
    private readonly ConditionalWeakTable<T, Ticket> storedTickets = [];

    internal T Read(Reader reader)
    {
        var ticket = Ticket.Retain(reader.ReadToken(), TicketKind.Provider).Hold();
        var callback = open(ticket);
        storedTickets.Add(callback, ticket);
        return callback;
    }

    internal void Write(Writer writer, T value)
    {
        ArgumentNullException.ThrowIfNull(value);

        if (storedTickets.TryGetValue(value, out var ticket))
        {
            writer.Lend(ticket);
        }
        else
        {
            writer.Give(Host.Implement(implement, new HostObject(value, (_, request) => call(value, request))));
        }
    }
}
