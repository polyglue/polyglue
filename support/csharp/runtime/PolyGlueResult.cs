#nullable enable

using System;

namespace PolyGlue;

// A business result: the success value of an operation or its declared failure. A failure is an ordinary value, not an exception, and PolyGlueException stays for failures of the call itself.
public sealed record PolyGlueResult<TSuccess, TFailure>
{
    private readonly TSuccess storedValue;
    private readonly TFailure storedError;

    private PolyGlueResult(bool isSuccess, TSuccess value, TFailure error)
    {
        IsSuccess = isSuccess;
        storedValue = value;
        storedError = error;
    }

    public bool IsSuccess { get; }

    // The success value, which throws InvalidOperationException on a failure.
    public TSuccess Value => IsSuccess ? storedValue : throw new InvalidOperationException("The result is a failure, so it has no value");

    // The failure, which throws InvalidOperationException on a success.
    public TFailure Error => IsSuccess ? throw new InvalidOperationException("The result is a success, so it has no error") : storedError;

    public static PolyGlueResult<TSuccess, TFailure> Success(TSuccess value)
    {
        return new PolyGlueResult<TSuccess, TFailure>(true, value, default!);
    }

    public static PolyGlueResult<TSuccess, TFailure> Failure(TFailure error)
    {
        return new PolyGlueResult<TSuccess, TFailure>(false, default!, error);
    }

    public override string ToString()
    {
        return IsSuccess ? $"Success({storedValue})" : $"Failure({storedError})";
    }
}
