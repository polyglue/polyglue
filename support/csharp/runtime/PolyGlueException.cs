#nullable enable

using System;

namespace PolyGlue;

public sealed class PolyGlueException : Exception
{
    public PolyGlueException(PolyGlueStatus status) : this(status, null)
    {
    }

    public PolyGlueException(PolyGlueStatus status, string? message) : base(message is null ? $"PolyGlue status {status} ({(uint)status})" : $"PolyGlue status {status} ({(uint)status}): {message}")
    {
        Status = status;
    }

    public PolyGlueStatus Status { get; }

    // A code outside the ABI range is an internal error, because the ABI gives it no other meaning.
    internal static PolyGlueException From(uint code)
    {
        var status = code <= (uint)PolyGlueStatus.DeadlineExceeded ? (PolyGlueStatus)code : PolyGlueStatus.InternalError;
        return new PolyGlueException(status);
    }

    internal static void Check(uint code)
    {
        if (code != (uint)PolyGlueStatus.Ok)
        {
            throw From(code);
        }
    }

    // Reads the message of the error details a failed call published, and releases them on every path.
    internal static unsafe void Check(uint code, nint details)
    {
        if (details == 0)
        {
            Check(code);
            return;
        }

        string? message = null;

        try
        {
            PolyGlueBytesView view;

            if (PolyGlueBridge.ErrorMessage(details, &view) == (uint)PolyGlueStatus.Ok && view.Size > 0 && view.Size <= int.MaxValue)
            {
                message = System.Text.Encoding.UTF8.GetString(view.Data, (int)view.Size);
            }
        }
        finally
        {
            PolyGlueBridge.ErrorRelease(details);
        }

        if (code != (uint)PolyGlueStatus.Ok)
        {
            var status = code <= (uint)PolyGlueStatus.DeadlineExceeded ? (PolyGlueStatus)code : PolyGlueStatus.InternalError;
            throw new PolyGlueException(status, message);
        }
    }
}
