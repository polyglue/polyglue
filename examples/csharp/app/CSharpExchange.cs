using System;
using System.Threading;
using System.Threading.Tasks;
using Books;
using PolyGlue;

namespace LedgerChecks;

// An exchange that answers asynchronously, as an HTTP client would. Every caller reaches it through its service slot.
public sealed class CSharpExchange : Exchange
{
    private static int refreshes;

    // Completes when a caller cancels the quote this exchange is waiting on.
    public static TaskCompletionSource Stopped { get; } = new(TaskCreationOptions.RunContinuationsAsynchronously);

    public static int Refreshes => Volatile.Read(ref refreshes);

    public async Task<Amount> QuoteAsync(string currency, CancellationToken cancellationToken)
    {
        await Task.Yield();
        return new Amount(currency == "BRL" ? 520 : 100, currency);
    }

    public async Task RefreshAsync(CancellationToken cancellationToken)
    {
        await Task.Delay(1, cancellationToken);
        Interlocked.Increment(ref refreshes);
    }

    public async Task<Amount> WaitAsync(string currency, CancellationToken cancellationToken)
    {
        try
        {
            await Task.Delay(Timeout.Infinite, cancellationToken);
        }
        catch (OperationCanceledException)
        {
            Stopped.TrySetResult();
            throw;
        }

        return new Amount(0, currency);
    }

    public async Task<bool> HoldAsync(CancellationToken token)
    {
        await Task.Delay(Timeout.Infinite, token);
        return false;
    }

    public async Task<long> ConvertAsync(long cents, CancellationToken cancellationToken)
    {
        await Task.Yield();

        if (cents < 0)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidArgument, "The exchange cannot convert a negative amount");
        }

        return cents * 2;
    }
}
