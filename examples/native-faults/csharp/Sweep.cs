using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.CompilerServices;
using PolyGlue;
using VaultKit;

namespace VaultChecks;

// Fails every C++ allocation of the app binary in turn, from the C# class through the generated P/Invoke bridge into the C++ vault and back into a C# delegate. Each call must either return the exact result or throw a typed PolyGlueException, and must leave no allocation behind.
internal sealed class Sweep
{
    private string scenario = "";
    private long point = -1;

    private void Expect(bool condition, string what)
    {
        if (!condition)
        {
            throw new InvalidOperationException($"{scenario}: allocation point {point} failed the check: {what}");
        }
    }

    private static Entry Rent() => new("rent", 1200, Kind.Withdrawal, [0, 255, 128], ["home", "monthly"], "\u00e9 paid");

    private void Store(Vault vault)
    {
        var stored = vault.Store(Rent());
        Expect(stored.Label == "main: rent", "the stored label");
        Expect(stored.Receipt.SequenceEqual(new byte[] { 0, 255, 128 }), "the stored receipt");
        Expect(stored.Tags.SequenceEqual(["home", "monthly", "kept"]), "the stored tags");
        Expect(stored.Memo == "\u00e9 paid", "the stored memo");
    }

    private void Labels(Vault vault)
    {
        Expect(vault.Labels("home ").SequenceEqual(["home rent", "home food"]), "the labels");
    }

    private void Totals(Vault vault)
    {
        var food = new Entry("food", 300, Kind.Withdrawal, [], [], null);
        var totals = vault.Totals([Rent(), Rent(), food]);
        Expect(totals.Count == 2 && totals["rent"] == 2400 && totals["food"] == 300, "the totals");
    }

    private void Find(Vault vault)
    {
        Expect(vault.Find("rent")?.Memo == "monthly", "the found entry");
        Expect(vault.Find(null) is null, "the missing entry");
    }

    private void Withdraw(Vault vault)
    {
        Expect(vault.Withdraw(40) == PolyGlueResult<long, Refusal>.Success(60), "the allowed withdrawal");
        Expect(vault.Withdraw(400) == PolyGlueResult<long, Refusal>.Failure(Refusal.Overdrawn), "the refused withdrawal");
    }

    // The sentinel lives only in this frame, so once it returns nothing but the bridge could keep the delegate and its target alive.
    [MethodImpl(MethodImplOptions.NoInlining)]
    private static WeakReference Audited(Vault vault, out string? audited, out PolyGlueException? failure)
    {
        var sentinel = new AuditSentinel();
        var released = new WeakReference(sentinel);
        audited = null;
        failure = null;

        try
        {
            audited = vault.Review(sentinel.Line);
        }
        catch (PolyGlueException error)
        {
            failure = error;
        }

        return released;
    }

    private void Review(Vault vault)
    {
        var released = Audited(vault, out var audited, out var failure);
        GC.Collect();
        GC.WaitForPendingFinalizers();
        GC.Collect();
        Expect(!released.IsAlive, "the delegate the bridge rooted is released");

        if (failure is not null)
        {
            throw failure;
        }

        Expect(audited == "audited coffee 2", "the audit line");
    }

    private void Branch(Vault vault)
    {
        var branch = vault.Branch("north");

        try
        {
            Expect(branch.Labels("").SequenceEqual(["rent", "food"]), "the branch labels");
            Expect(branch.Store(Rent()).Label == "main/north: rent", "the branch label");
        }
        finally
        {
            branch.Dispose();
        }
    }

    private void Offices(Vault vault)
    {
        var offices = vault.Offices(["north", "south"]);

        try
        {
            Expect(offices.Count == 2 && offices["north"].Name == "north", "the offices");
            Expect(offices["south"].Vaults.Select(kept => kept.Store(Rent()).Label).SequenceEqual(["main/south/front: rent", "main/south/back: rent"]), "the vaults of an office");
        }
        finally
        {
            foreach (var kept in offices.Values.SelectMany(office => office.Vaults))
            {
                kept.Dispose();
            }
        }
    }

    private long Points(Vault vault, string name, Action<Vault> call)
    {
        scenario = name;

        // A first call creates what the runtime keeps for the process, so the sweep starts from a settled baseline.
        point = -1;
        call(vault);

        for (point = 0; ; point++)
        {
            var baseline = FaultControls.Live();
            var completed = false;
            FaultControls.Arm(point);

            try
            {
                call(vault);
                completed = true;
            }
            catch (PolyGlueException error)
            {
                Expect(error.Status is PolyGlueStatus.ResourceExhausted or PolyGlueStatus.ProviderFailed, $"the error status {error.Status}");
            }

            var fired = FaultControls.Disarm() != 0;
            GC.Collect();
            GC.WaitForPendingFinalizers();
            GC.Collect();
            var left = FaultControls.Live() - baseline;
            Expect(left == 0, $"the live allocations, {left} left");

            if (!fired)
            {
                Expect(completed, "the call without an injected failure");
                return point;
            }
        }
    }

    public void Run()
    {
        FaultControls.Install();
        var vault = ServiceRegistry.Get<Vault>();
        var scenarios = new List<(string Name, Action<Vault> Call)> { ("store a record", Store), ("list labels", Labels), ("sum a list of records", Totals), ("find an optional record", Find), ("return a business result", Withdraw), ("call back the caller", Review), ("return an interface", Branch), ("return nested interfaces", Offices) };
        long points = 0;

        foreach (var (name, call) in scenarios)
        {
            var reached = Points(vault, name, call);
            scenario = name;
            Expect(reached > 0, "an allocation point");
            Console.WriteLine($"{name,-26} {reached} allocation points");
            points += reached;
        }

        vault.Dispose();
        FaultControls.Clear();
        Console.WriteLine($"Generated C# bridge fault sweep passed: {scenarios.Count} calls, {points} injected failures");
    }
}
