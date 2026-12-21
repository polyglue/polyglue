using System;
using System.Collections.Generic;
using System.Linq;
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
        Console.WriteLine("C# listeners and subscriptions passed");
    }
}
