#nullable enable

using System;
using System.Threading;
using System.Threading.Tasks;

namespace PolyGlue.Internal;

// One async call into native code. Cancelling its token asks native code to stop, and the task ends with the status native code ends with.
internal sealed unsafe class Operation<T>
{
    private readonly TaskCompletionSource<T> storedResult = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private readonly Token storedToken;
    private readonly Func<Reader, T>? storedRead;
    private readonly CancellationToken storedCancellation;
    private CancellationTokenRegistration storedRegistration;

    private Operation(Token token, Func<Reader, T>? read, CancellationToken cancellation)
    {
        storedToken = token;
        storedRead = read;
        storedCancellation = cancellation;
    }

    // A call without a result has no read.
    internal static Task<T> Follow(Token token, Func<Reader, T>? read, CancellationToken cancellation)
    {
        var operation = new Operation<T>(token, read, cancellation);

        // A cancel that comes after the end names a released operation, which the runtime ignores.
        operation.storedRegistration = cancellation.UnsafeRegister(static state => _ = Native.AsyncCancel(((Operation<T>)state!).storedToken, null), operation);

        try
        {
            Signal.Ready(token, &Native.AsyncWatch, operation.Finish);
        }
        catch (PolyGlueException)
        {
            operation.Release();
            throw;
        }

        return operation.storedResult.Task;
    }

    private void Finish()
    {
        BytesView result = default;
        Token owner = default;
        nint details = 0;
        var status = storedRead is null ? Native.AsyncTake(storedToken, null, 0, null, &details) : Native.AsyncTake(storedToken, &result, (ulong)sizeof(BytesView), &owner, &details);
        Release();

        if (status == PolyGlueStatus.Cancelled && storedCancellation.IsCancellationRequested)
        {
            Native.ErrorDestroy(details);
            storedResult.SetCanceled(storedCancellation);
            return;
        }

        try
        {
            Failure.Require(status, details);
            storedResult.SetResult(storedRead is null ? default! : storedRead(new Reader(result)));
        }
        catch (Exception error)
        {
            storedResult.SetException(error);
        }
        finally
        {
            if (!owner.IsEmpty)
            {
                _ = Native.ValueRelease(owner, null);
            }
        }
    }

    private void Release()
    {
        storedRegistration.Unregister();
        _ = Native.AsyncRelease(storedToken, null);
    }
}
