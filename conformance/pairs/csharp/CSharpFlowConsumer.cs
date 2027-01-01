using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// Awaits the operations and reads the streams of a partner from C# and records each passed case.
internal sealed class CSharpFlowConsumer
{
    private readonly FlowPartner partner;
    private readonly CSharpRecorder recorder;

    internal CSharpFlowConsumer(FlowPartner partner, string provider)
    {
        this.partner = partner;
        recorder = new CSharpRecorder(provider);
    }

    internal async Task VerifyAsync()
    {
        await VerifyCategoriesAsync();
        await VerifyThreadAsync();
        await VerifyCompletionAsync();
        await VerifyCancellationAsync();
        await VerifyEndsAsync();
        await VerifyDemandAsync();
    }

    private async Task VerifyCategoriesAsync()
    {
        var rules = new CSharpModelPartner();
        var names = new[] { "a", "b" };
        var page = new BuyerPage([new Buyer("a", Level.Low)], 41);
        var outcome = PolyGlueResult<string, Level>.Success("fine");
        var values = await partner.AnswerCountAsync(5) == 6 && CSharpModelEquality.Same(await partner.AnswerNamesAsync(names), rules.NextNames(names)) && CSharpModelEquality.Same(await partner.AnswerPageAsync(page), rules.NextPage(page));
        var wrapped = await partner.AnswerNoteAsync(null) == "found" && await partner.AnswerNoteAsync("found") is null && await partner.AnswerOutcomeAsync(outcome) == rules.NextOutcome(outcome);
        var references = (await partner.AnswerCounterAsync("late")).Add(6) == 6 && (await partner.AnswerStepAsync(30))(3) == 33;
        await partner.AnswerNothingAsync();
        RequireAsync(values && wrapped && references, "every-return-category");
    }

    private async Task VerifyThreadAsync()
    {
        var caller = Environment.CurrentManagedThreadId;
        var thread = 0;
        var answer = await partner.CallFromThreadAsync(value =>
        {
            thread = Environment.CurrentManagedThreadId;
            return value + 10;
        }, 8);
        recorder.Require(answer == 18 && thread != 0 && thread != caller, "callbacks.callback.thread-affinity", "callback-and-stream");
    }

    private async Task VerifyCompletionAsync()
    {
        RequireAsync(await partner.AnswerAtOnceAsync(7) == 7, "inline-completion");
        var delayed = partner.AnswerWhenOpenAsync(8);
        await Task.Delay(20);
        var early = delayed.IsCompleted;
        partner.Open();
        RequireAsync(!early && await delayed == 8, "delayed-completion");
        RequireAsync(await CSharpRecorder.FailureAsync(() => partner.FailAsync()) == PolyGlueStatus.ProviderFailed, "error");
    }

    // The cancelled call ends at once, and the partner may work until stop is called.
    private async Task VerifyCancellationAsync()
    {
        using var source = new CancellationTokenSource();
        var endless = partner.RunEndlesslyAsync(source.Token);
        var started = await Becomes(partner.IsRunning);
        await source.CancelAsync();
        var cancelled = await IsCancelled(endless);
        partner.Stop();
        RequireAsync(started && cancelled && await Becomes(() => !partner.IsRunning()), "cancellation");
    }

    private async Task VerifyEndsAsync()
    {
        var numbers = new List<int>();

        await foreach (var number in partner.StreamNumbers(100))
        {
            numbers.Add(number);
        }

        RequireStream(numbers.SequenceEqual(Enumerable.Range(0, 100)), "ordering");
        var items = new List<int>();
        var status = await CSharpRecorder.FailureAsync(async () =>
        {
            await foreach (var item in partner.StreamAndFail())
            {
                items.Add(item);
            }
        });
        RequireStream(items.SequenceEqual(new[] { 0, 1 }.Take(items.Count)) && status == PolyGlueStatus.ProviderFailed, "terminal-state");
    }

    // The loop asks for one number at a time, so the partner can be at most two numbers ahead of a slow reader.
    private async Task VerifyDemandAsync()
    {
        var items = new List<int>();
        var close = true;
        var streamed = false;

        await foreach (var item in partner.StreamEndlessly())
        {
            items.Add(item);
            await Task.Delay(30);
            close = close && partner.ProducedCount() <= items.Count + 2;
            streamed = partner.IsStreaming();

            if (items.Count == 6)
            {
                break;
            }
        }

        RequireStream(close, "backpressure");
        RequireStream(items.SequenceEqual(Enumerable.Range(0, 6)), "slow-consumer");
        RequireStream(streamed && await Becomes(() => !partner.IsStreaming()), "cancellation");
    }

    private static async Task<bool> IsCancelled(Task operation)
    {
        try
        {
            await operation;
        }
        catch (OperationCanceledException)
        {
            return true;
        }

        return false;
    }

    // Waits up to ten seconds until the condition holds.
    private static async Task<bool> Becomes(Func<bool> condition)
    {
        for (var attempt = 0; attempt < 10_000; ++attempt)
        {
            if (condition())
            {
                return true;
            }

            await Task.Delay(1);
        }

        return false;
    }

    private void RequireAsync(bool condition, string name) => recorder.Require(condition, $"async.async.{name}", "async");

    private void RequireStream(bool condition, string name) => recorder.Require(condition, $"streams.stream.{name}", "callback-and-stream");
}
