using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading.Tasks;
using PolyGlue;
using Subscriptions;

namespace LedgerChecks;

// The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all.
public static class SubscriptionsChecks
{
    public static void Verify()
    {
        using var monitor = BatteryMonitor.Create();
        var first = new List<int>();
        var second = new List<int>();
        monitor.SetListener(first.Add);
        Expect.True(monitor.Report(10) == 1, "the slot reaches the first listener");
        monitor.SetListener(second.Add);
        Expect.True(monitor.Report(20) == 1, "the slot reaches only the second listener");
        Expect.True(first.SequenceEqual(new[] { 10 }) && second.SequenceEqual(new[] { 20 }), "each listener received its level");
        monitor.SetListener(null);
        monitor.SetListener(null);
        Expect.True(monitor.Report(30) == 0, "a cleared slot reaches nobody");

        var alpha = new List<int>();
        var beta = new List<int>();
        using var one = monitor.Subscribe(alpha.Add);
        using var two = monitor.Subscribe(beta.Add);
        Expect.True(monitor.Report(40) == 2, "both subscriptions receive a level");
        one.Cancel();
        one.Cancel();
        Expect.True(!one.Active() && two.Active(), "cancelling one subscription leaves the other");
        Expect.True(monitor.Report(50) == 1, "only the active subscription receives a level");
        Expect.True(alpha.SequenceEqual(new[] { 40 }) && beta.SequenceEqual(new[] { 40, 50 }), "each subscription received its levels");

        monitor.Close();
        Expect.True(!two.Active(), "closing the monitor ends its subscriptions");
        Expect.True(monitor.Report(60) == 0 && beta.SequenceEqual(new[] { 40, 50 }), "a closed monitor reaches nobody");
        DeliverEveryLevelAsync().GetAwaiter().GetResult();
        MeasureInOrderAsync().GetAwaiter().GetResult();
        AskEveryCheckAsync().GetAwaiter().GetResult();
        Console.WriteLine("C# listeners and subscriptions passed");
    }

    // The feed waits for every listener before the next level, so none is lost, repeated or delivered twice at once.
    private static async Task DeliverEveryLevelAsync()
    {
        using var feed = LevelFeed.Create(8);
        var slot = new SlowListener();
        var other = new SlowListener();
        await feed.SetListenerAsync(slot);
        using var subscription = await feed.SubscribeAsync(other);

        var counts = await Task.WhenAll(feed.PublishAsync(1), feed.PublishAsync(2), feed.PublishAsync(3));
        Expect.True(counts.SequenceEqual(new[] { 2, 2, 2 }), "every level reaches both listeners");
        Expect.True(slot.Levels.SequenceEqual(new[] { 1, 2, 3 }) && other.Levels.SequenceEqual(slot.Levels), "every listener receives every level in order");
        Expect.True(!slot.Overlapped && !other.Overlapped, "a listener has one level at a time");

        var refusing = new SlowListener(refuses: true);
        await feed.SetListenerAsync(refusing);
        var status = PolyGlueStatus.Ok;

        try
        {
            await feed.PublishAsync(4);
        }
        catch (PolyGlueException error)
        {
            status = error.Status;
        }

        Expect.True(status == PolyGlueStatus.ProviderFailed, "the publisher hears about a listener that failed");
        Expect.True(refusing.Levels.SequenceEqual(new[] { 4 }) && other.Levels[^1] == 4, "the other listeners still receive the level");

        await feed.SetListenerAsync(null);
        await subscription.CancelAsync();
        await subscription.CancelAsync();
        Expect.True(!subscription.Active() && await feed.PublishAsync(5) == 0, "nobody listens any more");
        Expect.True(slot.Levels.Count == 3, "a replaced listener receives nothing more");
        await feed.CloseAsync();
    }
    // The meter asks a delegate about the next level only after the task of the one before it completed.
    private static async Task MeasureInOrderAsync()
    {
        using var meter = LevelMeter.Create();
        var listener = new SlowListener();
        var safe = await meter.MeasureAsync(5, async (level, cancellationToken) =>
        {
            await listener.ReceiveAsync(level, cancellationToken);
            return level <= 3;
        });
        Expect.True(safe == 3, "the meter counts the safe levels");
        Expect.True(listener.Levels.SequenceEqual(new[] { 1, 2, 3, 4, 5 }) && !listener.Overlapped, "the meter waits for each answer");
        var status = PolyGlueStatus.Ok;

        try
        {
            await meter.MeasureAsync(1, (level, cancellationToken) => Task.FromException<bool>(new InvalidOperationException("The sensor is offline")));
        }
        catch (PolyGlueException error)
        {
            status = error.Status;
        }

        Expect.True(status == PolyGlueStatus.ProviderFailed, "the caller hears about a check that failed");
    }

    // Every place that holds a check asks it, and C# asks the ones that C++ hands over.
    private static async Task AskEveryCheckAsync()
    {
        const string label = LevelUnit.Percent + LevelUnit.MilliVolt;
        Expect.True(label == "%mV \"raw\"" && LevelMark.Unknown == -1 && LevelMark.Percent == -100 && LevelMark.Lowest == long.MinValue, "a name holds plain values");
        Expect.True(LevelMark.Strict && LevelMark.Step == 0.1f && LevelAuditor.FirstLevel == 1 && LevelMeter.LastLevel == 100, "every interface can hold constants");
        using var meter = LevelMeter.Create();
        LevelCheck safe = (level, cancellationToken) => Task.FromResult(true);
        LevelCheck unsafeLevel = (level, cancellationToken) => Task.FromResult(false);
        meter.Begin(1, async (level, cancellationToken) =>
        {
            await Task.Delay(2, cancellationToken);
            return level == 1;
        });
        Expect.True(await meter.OutcomeAsync(), "the check of an ended call still answers");
        meter.Keep(safe);
        Expect.True(await meter.RecheckAsync(1), "the meter keeps the check");
        meter.Keep(null);
        Expect.True(!await meter.RecheckAsync(1), "the meter dropped the check");
        Expect.True(await meter.AnnotateAsync(7, (level, unit, cancellationToken) => Task.FromResult($"{level}{unit}")) == "7%", "the callback writes a note");

        var limit = meter.Limit(2);
        Expect.True(await limit(2) && !await limit(3), "C# asks a returned check");
        Expect.True(await meter.MeasureAsync(5, limit) == 2, "a returned check crosses back");
        Expect.True(await meter.ApplyAsync(new LevelRule("backup", unsafeLevel, safe)), "a rule asks its backup");
        Expect.True(!await meter.ApplyAsync(new LevelRule("strict", unsafeLevel, null)), "a rule works without a backup");
        Expect.True(await meter.TallyAsync(new[] { safe, unsafeLevel, limit }) == 2, "a list holds checks");
        Expect.True(await meter.InspectAsync(new LimitAuditor(), 1), "an implementation asks the check it receives");
        var exchanged = await meter.ExchangeAsync(async (auditor, check, cancellationToken) =>
        {
            var first = await auditor.AuditAsync(check, cancellationToken);
            return (level, token) => Task.FromResult(first && level == 2);
        });
        Expect.True(exchanged, "an async callback receives and returns references");
    }
}
