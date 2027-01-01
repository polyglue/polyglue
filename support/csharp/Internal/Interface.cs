#nullable enable

using System;

namespace PolyGlue.Internal;

// What C# knows of an interface of the IDL: the prefix of its functions, its proxy, and how native code calls a C# object that implements it. Each generated module registers its interfaces before any code of the app runs.
internal sealed unsafe class Interface<T>(string prefix, Func<Ticket, T> proxy, Action<T, uint, Request>? call = null) where T : class
{
    private static Interface<T>? registered;
    private static Derivation<T>[] derivations = [];

    internal static Interface<T> Type
    {
        get => registered ?? throw new PolyGlueException(PolyGlueStatus.InvalidArgument, $"{typeof(T)} is not an interface of a generated module");
        set => registered = value;
    }

    internal ServiceKey Key
    {
        get
        {
            Attachment.Require();
            ServiceKey key = default;
            ((delegate* unmanaged[Cdecl]<ServiceKey*, void>)Library.Function(prefix + "_wire_key"))(&key);
            return key;
        }
    }

    // Adds an interface that extends this one. The deepest comes first, so an object is known by the most derived interface it has.
    internal static void Extend<TDerived>(int depth) where TDerived : class, T
    {
        derivations = [.. derivations, new Derived<T, TDerived>(depth)];
        Array.Sort(derivations, static (left, right) => right.Depth.CompareTo(left.Depth));
    }

    internal T Read(Reader reader)
    {
        var token = reader.ReadToken();
        var own = Host.Find(reader.ReadUInt64(), reader.ReadUInt64());
        return own as T ?? Open(Ticket.Retain(token, TicketKind.Provider));
    }

    internal void Write(Writer writer, T value)
    {
        ArgumentNullException.ThrowIfNull(value);

        if (Proxy.Find(value) is { } ticket)
        {
            writer.Lend(ticket);
        }
        else
        {
            writer.Give(Implement(value));
        }
    }

    // The C# object behind an owner that came without its identity, or a proxy of any other object.
    internal T Find(Ticket ticket)
    {
        var token = ticket.Enter();
        var identity = stackalloc ulong[2];
        var status = ((delegate* unmanaged[Cdecl]<Token*, ulong*, PolyGlueStatus>)Library.Function(prefix + "_wire_identity"))(&token, identity);
        var own = status == PolyGlueStatus.Ok ? Host.Find(identity[0], identity[1]) as T : null;
        ticket.Exit();

        if (own is null)
        {
            return Open(ticket);
        }

        ticket.Dispose();
        return own;
    }

    // A proxy of the most derived interface that the object behind the ticket has.
    internal T Open(Ticket ticket)
    {
        foreach (var derivation in derivations)
        {
            if (derivation.Open(ticket) is { } derived)
            {
                return derived;
            }
        }

        return Wrap(ticket);
    }

    internal T Wrap(Ticket ticket)
    {
        return proxy(ticket);
    }

    // An owner of a C# object, which native code knows by the most derived interface it implements.
    internal Ticket Implement(T value)
    {
        foreach (var derivation in derivations)
        {
            if (derivation.Implement(value) is { } derived)
            {
                return derived;
            }
        }

        if (call is null)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidArgument, $"C# does not implement {typeof(T)}. Pass an object that came from PolyGlue");
        }

        return Host.Implement(prefix + "_wire_implement", new HostObject(value, (method, request) => call(value, method, request)));
    }

    internal bool Implements => call is not null;

    internal bool Supports(Ticket ticket)
    {
        var key = Key;
        var owner = ticket.Enter();

        try
        {
            return Native.ProviderSupports(owner, key.Contract, key.TableSize, null) == PolyGlueStatus.Ok;
        }
        finally
        {
            ticket.Exit();
        }
    }
}
