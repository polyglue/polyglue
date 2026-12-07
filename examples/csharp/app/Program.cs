using System;
using System.Threading;
using System.Threading.Tasks;
using Books;
using PolyGlue;

namespace LedgerChecks;

// Calls the C++ ledger from C#, hands C++ a C# accountant and clock, and awaits the C++ bank.
public static class Program
{
    public static async Task<int> Main()
    {
        VerifyLedger();
        VerifyServices();
        VerifyCreated();
        await VerifyBankAsync();
        await VerifyFactoriesAsync();
        VerifyConstants();
        Console.WriteLine("C# ledger checks passed");
        return 0;
    }

    private static void VerifyLedger()
    {
        // The garbage collector releases a reference you stop using. A using declaration disposes this one at once when the method ends.
        using var ledger = Ledger.Create("Ana");
        Expect.True(ledger.Holder() == "Ana", "A static factory reaches the C++ implementation");

        var salary = new Entry("Salário 💡", new Amount(500_000, "BRL"), Kind.Income, Marks.Starred | Marks.Locked, null, new byte[] { 0, 255, 7 }, 0.5, sbyte.MinValue);
        var rent = new Entry("rent", new Amount(long.MaxValue / 2, "BRL"), Kind.Expense, Marks.Starred, "May", null, -0.0, 127);
        Expect.True(ledger.Add(salary) == 1 && ledger.Add(rent) == 2, "C++ counts the entries C# adds");

        var found = ledger.Find("Salário 💡");
        Expect.True(found is not null && found.Title == salary.Title && found.Amount == salary.Amount && found.Kind == Kind.Income && found.Marks == (Marks.Starred | Marks.Locked), "A record with text, a nested record, an enum and flags round-trips");
        Expect.True(found!.Note is null && found.Receipt is not null && found.Receipt.AsSpan().SequenceEqual(new byte[] { 0, 255, 7 }) && found.Small == sbyte.MinValue, "Optional text, bytes and extreme integers round-trip");
        Expect.True(ledger.Find("rent") is { Note: "May", Receipt: null } r && double.IsNegative(r.Rate) && r.Small == 127, "Present optionals and negative zero round-trip");
        Expect.True(ledger.Find("missing") is null, "An absent optional record reaches C# as null");
        Expect.True(ledger.Total() == new Amount(500_000 - long.MaxValue / 2, "BRL"), "A record result reaches C#");

        var accountant = new RecordingAccountant();
        Expect.True(ledger.Watch(accountant, "rent") == 1 && accountant.Titles.Count == 1 && accountant.Titles[0] == "rent", "C++ calls a C# accountant passed as an argument");

        var failure = Expect.Throws<PolyGlueException>(() => ledger.Add(new Entry("", new Amount(1, "BRL"), Kind.Income, Marks.Starred, null, null, 0, 0)));
        Expect.True(failure.Status == PolyGlueStatus.InvalidArgument, "A C++ failure reaches C# with its status");

        var undeclared = Expect.Throws<PolyGlueException>(() => ledger.Add(new Entry("x", new Amount(1, "BRL"), (Kind)7, Marks.Starred, null, null, 0, 0)));
        Expect.True(undeclared.Status == PolyGlueStatus.InvalidArgument, "An undeclared enum value is rejected before it crosses");

        var lone = Expect.Throws<PolyGlueException>(() => ledger.Find("\ud800"));
        Expect.True(lone.Status == PolyGlueStatus.InvalidArgument, "Text with an unpaired surrogate is rejected before it crosses");
    }

    // The IDL names the C# teller, so the first call from C++ creates it once, before C# ever uses its service.
    private static void VerifyCreated()
    {
        Expect.True(CSharpTeller.Created == 0, "Nothing creates the teller before its first call");
        Expect.True(Ledger.Greeting("Ana") == "Olá, Ana" && Ledger.Greeting("Bia") == "Olá, Bia", "C++ calls the C# teller it created on first use");
        Expect.True(CSharpTeller.Created == 1 && ServiceRegistry.Contains<Teller>(), "The teller is created once and fills its slot");

        var message = Ledger.VaultFailure();
        Expect.True(message == "Creating LedgerChecks.ClosedVault for ledger.Vault failed: The vault is sealed", $"A failed creation reports the constructor's message: {message}");
    }

    private static void VerifyServices()
    {
        var ledger = Ledger.Create("Bia");
        ServiceRegistry.Clear<Clock>();
        Expect.True(!ServiceRegistry.Contains<Clock>(), "An empty slot reports no implementation");

        var missing = Expect.Throws<PolyGlueException>(() => ledger.CheckClock());
        Expect.True(missing.Status == PolyGlueStatus.MissingService, "C++ reading an empty slot fails with MissingService");

        ServiceRegistry.Set<Clock>(new FixedClock(42));
        Expect.True(ServiceRegistry.Contains<Clock>() && ledger.CheckClock() == 42, "C++ reads the clock C# set in its service slot");

        ServiceRegistry.Set<Clock>(new FixedClock(7));
        Expect.True(ledger.CheckClock() == 7 && ServiceRegistry.Get<Clock>().Now() == 7, "The last set wins in every language");

        ServiceRegistry.Clear<Clock>();
        Expect.True(!ServiceRegistry.Contains<Clock>(), "Clear empties the slot");
    }

    private static async Task VerifyBankAsync()
    {
        var bank = Bank.Shared();
        var settled = await bank.SettleAsync(3);
        Expect.True(settled == new Amount(300, "BRL"), "An async C++ result reaches C# through a Task");
        await bank.CloseAsync();

        var refused = await Expect.ThrowsAsync<PolyGlueException>(() => bank.SettleAsync(-2));
        Expect.True(refused.Status == PolyGlueStatus.InvalidArgument && refused.Message.EndsWith("The bank cannot settle in the past", StringComparison.Ordinal), "A failed async C++ call reaches C# with its message");

        using var cancellation = new CancellationTokenSource();
        var pending = bank.SettleAsync(-1, cancellation.Token);
        cancellation.Cancel();
        await Expect.ThrowsAsync<OperationCanceledException>(() => pending);
    }

    // Create() opens a new C++ bank each time, and Shared() always returns the one shared bank, whose async operations C# awaits.
    private static async Task VerifyFactoriesAsync()
    {
        var shared = Bank.Shared();
        var opened = Bank.Opened();
        Expect.True(await Bank.Shared().SettleAsync(2) == new Amount(200, "BRL"), "The shared bank answers an async call");
        Expect.True(Bank.Opened() == opened, "Shared() returns the bank it already opened");

        var created = Bank.Create();
        Expect.True(Bank.Opened() == opened + 1, "Create() opens a new bank");
        Expect.True(await created.SettleAsync(4) == new Amount(400, "BRL"), "A created bank answers an async call");
        Expect.True(await shared.SettleAsync(5) == new Amount(500, "BRL"), "The first shared reference still works");
    }

    private static void VerifyConstants()
    {
        Expect.True(LedgerConstants.MaxEntries == 100 && LedgerConstants.Greeting == "Olá" && LedgerConstants.Lowest == long.MinValue && LedgerConstants.Half == 0.5f, "Constants keep their exact values");
    }
}
