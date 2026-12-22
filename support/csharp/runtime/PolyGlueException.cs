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
        Explanation = message;
    }

    public PolyGlueStatus Status { get; }

    // The safe message the failing side gave, without the status prefix, which a failed C# producer passes to the reader.
    internal string? Explanation { get; }

    // The status native code receives when an implementation throws this: a failure status of its own, a value that its adapter could not convert, or else a provider failure.
    internal PolyGlueStatus ProviderStatus => Status > PolyGlueStatus.Ok && Status <= PolyGlueStatus.ProviderFailed || Status == PolyGlueStatus.ConversionFailed ? Status : PolyGlueStatus.ProviderFailed;

    // A code outside the ABI range is an internal error, because the ABI gives it no other meaning.
    internal static PolyGlueException From(uint code)
    {
        var status = code <= (uint)PolyGlueStatus.MissingBinary ? (PolyGlueStatus)code : PolyGlueStatus.InternalError;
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
        var failure = From(code, details);

        if (failure is not null)
        {
            throw failure;
        }
    }

    // Builds the exception for a failed call from its status and the message of its published details, and releases the details on every path. A successful call gives null.
    internal static unsafe PolyGlueException? From(uint code, nint details)
    {
        string? message = null;

        if (details != 0)
        {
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
        }

        if (code == (uint)PolyGlueStatus.Ok)
        {
            return null;
        }

        var status = code <= (uint)PolyGlueStatus.MissingBinary ? (PolyGlueStatus)code : PolyGlueStatus.InternalError;
        return new PolyGlueException(status, message);
    }
}
