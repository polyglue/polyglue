#nullable enable

using System;
using System.Text;

namespace PolyGlue.Internal;

// Turns the status and the details of a failed call into an exception, and an exception of the app into what native code receives.
internal static unsafe class Failure
{
    internal static void Require(PolyGlueStatus status, nint details = 0)
    {
        if (status != PolyGlueStatus.Ok)
        {
            throw Read(status, details);
        }
    }

    // Reads the message of the details and releases them. A code outside the ABI is an internal error.
    internal static PolyGlueException Read(PolyGlueStatus status, nint details = 0)
    {
        var known = Enum.IsDefined(status) ? status : PolyGlueStatus.InternalError;

        if (details == 0)
        {
            return new PolyGlueException(known);
        }

        var view = Native.ErrorMessage(details);
        var message = view.Size == 0 ? null : Encoding.UTF8.GetString(view.Data, (int)view.Size);
        Native.ErrorDestroy(details);
        return new PolyGlueException(known, message);
    }

    // Fails a call that native code made, and returns its status.
    internal static PolyGlueStatus Publish(Exception error, nint* details)
    {
        var message = Message(error);

        fixed (byte* data = message)
        {
            return Native.Fail(Status(error), new BytesView(data, (ulong)message.Length), details);
        }
    }

    internal static void Publish(Exception error, Completion completion)
    {
        var message = Message(error);

        fixed (byte* data = message)
        {
            _ = Native.AsyncFail(completion, Terminal(error), new BytesView(data, (ulong)message.Length), null);
        }
    }

    // Ends a stream whose producer failed.
    internal static void Publish(Exception error, Token producer)
    {
        var message = Message(error);
        nint details = 0;

        fixed (byte* data = message)
        {
            Native.ErrorPublish(&details, Terminal(error), default, default, new BytesView(data, (ulong)message.Length));
        }

        _ = details == 0 ? Native.StreamEnd(producer, Terminal(error), null) : Native.StreamFail(producer, details, null);
    }

    // A PolyGlueException keeps its status, and any other exception is a failure of the implementation.
    private static PolyGlueStatus Status(Exception error)
    {
        return error switch
        {
            PolyGlueException { Status: not PolyGlueStatus.Ok } known => known.Status,
            OperationCanceledException => PolyGlueStatus.Cancelled,
            _ => PolyGlueStatus.ProviderFailed,
        };
    }

    // DrainPending and NotReady describe a call that is not over, so nothing ends with them.
    private static PolyGlueStatus Terminal(Exception error)
    {
        var status = Status(error);
        return status is PolyGlueStatus.DrainPending or PolyGlueStatus.NotReady ? PolyGlueStatus.ProviderFailed : status;
    }

    // The app can override the message of its exception, so reading it can fail too.
    private static byte[] Message(Exception error)
    {
        try
        {
            return Encoding.UTF8.GetBytes((error as PolyGlueException)?.Explanation ?? error.Message);
        }
        catch (Exception)
        {
            return [];
        }
    }
}
