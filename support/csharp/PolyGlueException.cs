#nullable enable

using System;

namespace PolyGlue;

// A call between languages that failed, with its status and the message of the side that failed.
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

    // The message without the status, which a failed C# implementation passes to its caller.
    internal string? Explanation { get; }
}
