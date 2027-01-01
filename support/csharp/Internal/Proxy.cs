#nullable enable

using System;
using System.Threading;
using System.Threading.Tasks;

namespace PolyGlue.Internal;

// The base of the generated classes that stand for an object of another language. Disposing one releases the object now instead of when the collector finds it.
internal abstract class Proxy(Ticket ticket) : IDisposable
{
    private readonly Ticket storedTicket = ticket.Hold();

    public void Dispose()
    {
        storedTicket.Dispose();
    }

    // The ticket of an object that already belongs to native code.
    internal static Ticket? Find(object value)
    {
        return (value as Proxy)?.storedTicket;
    }

    protected void Invoke(string function, Action<Writer>? write) => Call.Invoke(function, write, storedTicket);
    protected T Invoke<T>(string function, Action<Writer>? write, Func<Reader, T> read) => Call.Invoke(function, write, read, storedTicket);
    protected Task Start(string function, Action<Writer>? write, CancellationToken cancellationToken) => Call.Start(function, write, cancellationToken, storedTicket);
    protected Task<T> Start<T>(string function, Action<Writer>? write, Func<Reader, T> read, CancellationToken cancellationToken) => Call.Start(function, write, read, cancellationToken, storedTicket);
}
