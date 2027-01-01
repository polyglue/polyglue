using System;
using System.Collections.Generic;
using System.Threading;
using System.Threading.Tasks;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// The partner that C# implements for async operations and streams.
internal sealed class CSharpFlowPartner : FlowPartner
{
    private readonly CSharpModelPartner models = new();
    private readonly SemaphoreSlim gate = new(0);
    private int produced;
    private volatile TaskCompletionSource stopping = new();
    private volatile bool running;
    private volatile bool streaming;

    public Task<int> AnswerCountAsync(int value, CancellationToken cancellationToken) => Later(() => value + 1);

    public Task<IReadOnlyList<string>> AnswerNamesAsync(IReadOnlyList<string> value, CancellationToken cancellationToken) => Later(() => models.NextNames(value));

    public Task<BuyerPage> AnswerPageAsync(BuyerPage value, CancellationToken cancellationToken) => Later(() => models.NextPage(value));

    public Task<string?> AnswerNoteAsync(string? value, CancellationToken cancellationToken) => Later(() => models.NextNote(value));

    public Task<PolyGlueResult<string, Level>> AnswerOutcomeAsync(PolyGlueResult<string, Level> value, CancellationToken cancellationToken) => Later(() => models.NextOutcome(value));

    public Task<Counter> AnswerCounterAsync(string label, CancellationToken cancellationToken) => Later<Counter>(() => new CSharpCounter(label, 0));

    public Task<Step> AnswerStepAsync(int amount, CancellationToken cancellationToken) => Later<Step>(() => value => value + amount);

    public Task AnswerNothingAsync(CancellationToken cancellationToken) => Task.Delay(1, CancellationToken.None);

    // A long-running task gets a thread of its own.
    public Task<int> CallFromThreadAsync(Step step, int value, CancellationToken cancellationToken) => Task.Factory.StartNew(() => step(value), CancellationToken.None, TaskCreationOptions.LongRunning, TaskScheduler.Default);

    public Task<int> AnswerAtOnceAsync(int value, CancellationToken cancellationToken) => Task.FromResult(value);

    public async Task<int> AnswerWhenOpenAsync(int value, CancellationToken cancellationToken)
    {
        await gate.WaitAsync(CancellationToken.None);
        return value;
    }

    public void Open()
    {
        gate.Release();
    }

    public Task<int> FailAsync(CancellationToken cancellationToken) => Later<int>(() => throw new InvalidOperationException("The C# partner fails"));

    public async Task<int> RunEndlesslyAsync(CancellationToken cancellationToken)
    {
        var stopped = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
        stopping = stopped;
        running = true;

        try
        {
            await stopped.Task.WaitAsync(cancellationToken);
        }
        finally
        {
            running = false;
        }

        return 0;
    }

    public void Stop()
    {
        stopping.TrySetResult();
    }

    public bool IsRunning() => running;

    public async IAsyncEnumerable<int> StreamNumbers(int count)
    {
        for (var number = 0; number < count; ++number)
        {
            await Task.Yield();
            yield return number;
        }
    }

    public IAsyncEnumerable<int> StreamEndlessly()
    {
        Volatile.Write(ref produced, 0);
        streaming = true;
        return Numbers();
    }

    public bool IsStreaming() => streaming;

    public int ProducedCount() => Volatile.Read(ref produced);

    public async IAsyncEnumerable<int> StreamAndFail()
    {
        yield return 0;
        await Task.Yield();
        yield return 1;
        throw new InvalidOperationException("The C# partner fails");
    }

    private async IAsyncEnumerable<int> Numbers()
    {
        try
        {
            while (true)
            {
                await Task.Yield();
                yield return Volatile.Read(ref produced);
                Interlocked.Increment(ref produced);
            }
        }
        finally
        {
            streaming = false;
        }
    }

    private static async Task<T> Later<T>(Func<T> work)
    {
        await Task.Delay(1);
        return work();
    }
}
