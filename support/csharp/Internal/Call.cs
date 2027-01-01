#nullable enable

using System;
using System.Threading;
using System.Threading.Tasks;

namespace PolyGlue.Internal;

// Calls a function of a module by its name. The writer writes its arguments and the reader reads its result.
internal static unsafe class Call
{
    internal static void Invoke(string function, Action<Writer>? write, Ticket? self = null)
    {
        Run(function, write, self, out var owner);
        Release(owner);
    }

    internal static T Invoke<T>(string function, Action<Writer>? write, Func<Reader, T> read, Ticket? self = null)
    {
        var result = Run(function, write, self, out var owner);

        try
        {
            return read(new Reader(result));
        }
        finally
        {
            Release(owner);
        }
    }

    internal static Task Start(string function, Action<Writer>? write, CancellationToken cancellationToken, Ticket? self = null)
    {
        return Start<bool>(function, write, null, cancellationToken, self);
    }

    internal static Task<T> Start<T>(string function, Action<Writer>? write, Func<Reader, T>? read, CancellationToken cancellationToken, Ticket? self = null)
    {
        if (cancellationToken.IsCancellationRequested)
        {
            return Task.FromCanceled<T>(cancellationToken);
        }

        Run(function, write, self, out var operation);
        return Operation<T>.Follow(operation, read, cancellationToken);
    }

    private static BytesView Run(string function, Action<Writer>? write, Ticket? self, out Token owner)
    {
        Attachment.Require();
        using var writer = new Writer();
        write?.Invoke(writer);
        var call = new WireCall { Self = self?.Enter() ?? default };
        PolyGlueStatus status;

        try
        {
            fixed (byte* arguments = writer.Bytes)
            {
                call.Arguments = new BytesView(arguments, (ulong)writer.Bytes.Length);
                status = ViewCall.Run((delegate* unmanaged[Cdecl]<WireCall*, PolyGlueStatus>)Library.Function(function), &call, writer.Views);
            }
        }
        finally
        {
            self?.Exit();
        }

        Failure.Require(status, call.Details);
        writer.Sent();
        owner = call.Owner;
        return call.Result;
    }

    private static void Release(Token owner)
    {
        if (!owner.IsEmpty)
        {
            _ = Native.ValueRelease(owner, null);
        }
    }
}
