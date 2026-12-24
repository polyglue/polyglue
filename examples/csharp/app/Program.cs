using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Threading;
using System.Threading.Tasks;
using Books;
using Forex;
using PolyGlue;

namespace LedgerChecks;

// Calls the C++ ledger from C#, hands C++ a C# accountant and clock, and awaits the C++ bank.
public static class Program
{
    public static async Task<int> Main()
    {
        VerifyLedger();
        VerifyCollections();
        VerifyTime();
        VerifyResults();
        VerifyVariants();
        VerifyGenerics();
        await VerifyCancellation();
        await VerifyAsyncImplementations();
        VerifyInheritance();
        await VerifyAsyncInheritance();
        VerifyHeldReferences();
        VerifyServices();
        VerifyCreated();
        await VerifyBankAsync();
        await VerifyFactoriesAsync();
        VerifyConstants();
        VerifyImports();
        VerifyCallbacks();
        VerifyBuffers();
        VerifyEquality();
        VerifyNames();
        VerifyDisposedService();
        VerifyCombinedCallbacks();
        await VerifyFailedResults();
        await VerifyQuietStream();
        await VerifyWeakReferencesAsync();
        await VerifyStreams();
        CameraChecks.Verify();
        SubscriptionsChecks.Verify();
        VerifyDetach();
        await ClosedCallerChecks.Verify();
        Expect.True(typeof(Program).Assembly.GetName().Name == "Ledger.Checks", "The module YAML names the assembly");
        Console.WriteLine("C# ledger checks passed");
        return 0;
    }

    private static void VerifyLedger()
    {
        // The garbage collector releases a reference you stop using. A using declaration disposes this one at once when the method ends.
        using var ledger = Ledger.Create("Ana");
        Expect.True(ledger.Owner() == "Ana", "A static factory reaches the C++ implementation");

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

    // Every collection crosses from C# to C++, into the C# auditor, back to C++ and back to C#, which each add one item.
    private static void VerifyCollections()
    {
        ServiceRegistry.Set<Auditor>(new CountingAuditor());
        var daily = new[] { int.MinValue, 0, int.MaxValue };
        Budget Make(Kind[] kinds, short[]? adjustments) => new(daily, [true], [float.NegativeInfinity], kinds, ["Olá", ""], [[], [1, 2]], [new Amount(1, "BRL")], adjustments, new HashSet<string> { "home" }, new Dictionary<string, int> { ["food"] = 300 }, [["a"], []]);
        var budget = Make([Kind.Expense], [short.MinValue]);
        daily[0] = 1;
        Expect.True(budget.Daily[0] == int.MinValue, "A record keeps its own copy of an array");

        var planned = Ledger.Plan(budget);
        Expect.True(planned.Daily.SequenceEqual([int.MinValue, 0, int.MaxValue, 5, 7]) && planned.Paid.SequenceEqual([true, false, true]) && planned.Rates.SequenceEqual([float.NegativeInfinity, 1.5F, 0.5F]), "Scalar arrays cross both ways");
        Expect.True(planned.Kinds.SequenceEqual([Kind.Expense, Kind.Income, Kind.Expense]) && planned.Payees.SequenceEqual(["Olá", "", "csharp", "cpp"]), "Lists of enums and text cross both ways");
        Expect.True(planned.Receipts.Count == 4 && planned.Receipts[1].SequenceEqual(new byte[] { 1, 2 }) && planned.Receipts[3].SequenceEqual(new byte[] { 0, 255 }), "Lists of bytes cross both ways");
        Expect.True(planned.Amounts.SequenceEqual([new Amount(1, "BRL"), new Amount(2, "EUR"), new Amount(3, "USD")]), "Lists of records cross both ways");
        Expect.True(planned.Adjustments is null && Ledger.Plan(Make([Kind.Expense], null)).Adjustments!.SequenceEqual(new short[] { -1 }), "Optional lists cross both ways");
        Expect.True(planned.Tags.SetEquals(["home", "csharp", "cpp"]) && planned.Limits.Count == 3 && planned.Limits["food"] == 300 && planned.Limits["cpp"] == 1, "Sets and maps cross both ways");
        Expect.True(planned.Groups.Count == 4 && planned.Groups[0].SequenceEqual(["a"]) && planned.Groups[1].Count == 0 && planned.Groups[3].SequenceEqual(["rent", "food"]), "Nested lists cross both ways");
        Expect.True(planned.Payees is not List<string> && planned.Tags is not HashSet<string>, "Received collections are read-only");

        var undeclared = Expect.Throws<PolyGlueException>(() => Ledger.Plan(Make([(Kind)9], null)));
        Expect.True(undeclared.Status == PolyGlueStatus.InvalidArgument, "Every enum in a list is checked before it crosses");
        ServiceRegistry.Clear<Auditor>();
    }

    // A calendar day, an exact instant, an exact duration and a uuid cross both ways, alone and inside a set.
    private static void VerifyTime()
    {
        var defaults = new Voucher("spring", new DateOnly(2028, 2, 29), new PolyGlueTimestamp(-1), PolyGlueDuration.FromTimeSpan(TimeSpan.FromMinutes(90)), [0, 127, 255], new PolyGlueTimestamp(253_402_300_799_999_999), new PolyGlueDuration(long.MinValue), [1, 2]);
        Expect.True(new Voucher("spring") == defaults, "A voucher takes the exact defaults of its dates, times and bytes");

        var id = Guid.Parse("00112233-4455-6677-8899-aabbccddeeff");
        var posted = PolyGlueTimestamp.FromDateTimeOffset(new DateTimeOffset(2024, 2, 28, 12, 0, 0, TimeSpan.Zero));
        var moved = Ledger.Postpone(new Payment(id, new DateOnly(2024, 2, 28), posted, new PolyGlueDuration(1_500), null, new HashSet<Guid>()));
        Expect.True(moved.Id == id && moved.Day == new DateOnly(2024, 2, 29), "A leap day crosses both ways");
        Expect.True(moved.Posted.Microseconds == posted.Microseconds + 1 && moved.Grace.Nanoseconds == 3_000 && moved.Reminder == new PolyGlueTimestamp(posted.Microseconds + 1 - 3_600_000_000), "Instants and durations keep every microsecond and nanosecond");
        Expect.True(moved.Payees.SetEquals([id]) && moved.Posted.ToDateTimeOffset() == new DateTimeOffset(2024, 2, 28, 12, 0, 0, TimeSpan.Zero).AddTicks(10), "A set of uuids crosses, and an instant converts back to DateTimeOffset");

        var early = Ledger.Postpone(new Payment(Guid.Empty, DateOnly.MinValue, new PolyGlueTimestamp(long.MinValue + 3_600_000_000), new PolyGlueDuration(-7), null, new HashSet<Guid>()));
        Expect.True(early.Day == new DateOnly(1, 1, 2) && early.Grace.Nanoseconds == -14 && early.Id == Guid.Empty, "The first day, a negative duration and the empty uuid cross");

        var agenda = new Agenda([DateOnly.MinValue, DateOnly.MaxValue], [new PolyGlueTimestamp(long.MinValue), new PolyGlueTimestamp(1)], [new PolyGlueDuration(-7)], [id, Guid.Empty, id], [new HashSet<string> { "oak" }, new HashSet<string>()], [new Dictionary<string, int> { ["oak"] = 2 }, new Dictionary<string, int>()]);
        var reversed = Ledger.Reverse(agenda);
        Expect.True(reversed.Days.SequenceEqual([DateOnly.MaxValue, DateOnly.MinValue]) && reversed.Starts.Select(start => start.Microseconds).SequenceEqual([1L, long.MinValue]) && reversed.Lengths.Single().Nanoseconds == -7, "Lists of dates, instants and durations keep every value in order");
        Expect.True(reversed.Ids.SequenceEqual([id, Guid.Empty, id]) && reversed.Groups[0].Count == 0 && reversed.Groups[1].SetEquals(["oak"]) && reversed.Tables[0].Count == 0 && reversed.Tables[1]["oak"] == 2, "Lists of uuid values, sets and maps keep each element");
        Expect.True(Math.Abs((PolyGlueTimestamp.Now().ToDateTimeOffset() - DateTimeOffset.UtcNow).TotalSeconds) < 5, "Now reads the clock in whole microseconds");
        Expect.True(Expect.Throws<InvalidOperationException>(() => early.Grace.ToTimeSpan()) is not null && Expect.Throws<ArgumentException>(() => PolyGlueTimestamp.FromDateTimeOffset(DateTimeOffset.UnixEpoch.AddTicks(1))) is not null, "Conversions that would round are rejected");

        var late = Expect.Throws<PolyGlueException>(() => Ledger.Postpone(new Payment(id, DateOnly.MaxValue, posted, new PolyGlueDuration(0), null, new HashSet<Guid>())));
        Expect.True(late.Status == PolyGlueStatus.InvalidDescriptor, "A day after the year 9999 is rejected");
    }

    // A Result crosses as a return value, an argument, a record field and inside lists and optionals, and a C# implementation returns both branches.
    private static void VerifyResults()
    {
        ServiceRegistry.Set<Auditor>(new CountingAuditor());
        Expect.True(Ledger.Approve(5) == PolyGlueResult<string, Refusal>.Success("approved 5") && Ledger.Approve(0) == PolyGlueResult<string, Refusal>.Failure(Refusal.Overdrawn), "Both branches of a C# implementation reach C# through C++");
        ServiceRegistry.Clear<Auditor>();
        Expect.True(Ledger.Settle(PolyGlueResult<PolyGlueUnit, string>.Success(PolyGlueUnit.Value)) == "settled" && Ledger.Settle(PolyGlueResult<PolyGlueUnit, string>.Failure("no funds")) == "failed: no funds", "A Result argument crosses with a void success");

        var reviewed = Ledger.Review(new Transfer(PolyGlueResult<string, Refusal>.Success("sent"), [PolyGlueResult<int, string>.Failure("first")], null));
        Expect.True(reviewed.Outcome == PolyGlueResult<string, Refusal>.Failure(Refusal.Overdrawn) && reviewed.Pending == PolyGlueResult<PolyGlueUnit, Refusal>.Failure(Refusal.Frozen), "Results in fields and optionals cross both ways");
        Expect.True(reviewed.History.SequenceEqual([PolyGlueResult<int, string>.Failure("first"), PolyGlueResult<int, string>.Success(1), PolyGlueResult<int, string>.Failure("late")]), "A list of results crosses both ways");
        Expect.True(Expect.Throws<InvalidOperationException>(() => _ = reviewed.Outcome.Value) is not null && reviewed.Outcome.Error == Refusal.Overdrawn, "A failure has an error and no value");

        var again = Ledger.Review(reviewed);
        Expect.True(again.Outcome.Value == "retry" && again.Pending is null, "A failed outcome turns into a success, and a pending result resolves");
        var undeclared = Expect.Throws<PolyGlueException>(() => Ledger.Review(new Transfer(PolyGlueResult<string, Refusal>.Failure((Refusal)5), [], null)));
        Expect.True(undeclared.Status == PolyGlueStatus.InvalidArgument, "An undeclared failure enum is rejected before it crosses");
    }

    // Every case of a variant crosses both ways, alone and inside a list, and C# pattern matching reads it.
    private static void VerifyVariants()
    {
        var wire = Ledger.SwitchMethod(new Method.Card("1234"));
        Expect.True(wire is Method.Wire { Value: { Cents: 4, Currency: "EUR" } }, "A string case turns into a record case");
        Expect.True(Ledger.SwitchMethod(wire) is Method.Cash && Ledger.SwitchMethod(new Method.Cash()) == new Method.Card("4111"), "An empty case crosses, and cases compare by value");

        var run = Ledger.Rotate(new Counter.Staffed(new CounterTeller()));
        Expect.True(run is Counter.Run { Value.Window: 4 } booth && booth.Value.Teller.Greet("Ana") == "Olá, Ana", "A variant case holds a record with a C# reference");
        Expect.True(Ledger.Rotate(run) is Counter.Staffed staffed && staffed.Value.Greet("Rui") == "Olá, Rui" && Ledger.Rotate(new Counter.Closed()) is Counter.Closed, "Variant cases with references cross both ways");

        var relief = Ledger.Rotate(new Counter.Shift([new CounterTeller(), new CounterTeller()]));
        var shift = Ledger.Rotate(relief);
        Expect.True(relief is Counter.Relief last && last.Value?.Greet("Bia") == "Olá, Bia" && shift is Counter.Shift { Value.Count: 2 } doubled && doubled.Value[1].Greet("Lia") == "Olá, Lia", "Variant cases with an optional and a list of C# references cross both ways");
        Expect.True(Ledger.Rotate(new Counter.Relief(null)) is Counter.Shift { Value.Count: 0 } && Ledger.Rotate(new Counter.Shift([])) is Counter.Relief { Value: null }, "Empty optional and list cases cross");
        var tiers = Ledger.Rotate(new Counter.Board(new Dictionary<string, Teller> { ["front"] = new CounterTeller() }));
        var board = Ledger.Rotate(new Counter.Tiers([[new CounterTeller()], [new CounterTeller()]]));
        Expect.True(tiers is Counter.Tiers rows && rows.Value[0][0].Greet("Ivo") == "Olá, Ivo" && board is Counter.Board keyed && keyed.Value.Count == 2 && keyed.Value["1"].Greet("Ola") == "Olá, Ola", "Variant cases with a map and nested lists of references cross both ways");
        var picked = Ledger.Rotate(new Counter.Pick(PolyGlueResult<Teller, string>.Success(new CounterTeller())));
        var refused = Ledger.Rotate(new Counter.Pick(PolyGlueResult<Teller, string>.Failure("late")));
        Expect.True(picked is Counter.Pick { Value.IsSuccess: true } chosen && chosen.Value.Value.Greet("Uma") == "Olá, Uma" && refused is Counter.Pick { Value.IsSuccess: false } late && late.Value.Error == "late in C++", "Variant cases with a result cross both ways");
        var blob = Ledger.Rotate(new Counter.Blob(PolyGlueData.Copy([5, 6])));
        Expect.True(blob is Counter.Blob shared && shared.Value.ToArray().SequenceEqual((byte[])[5, 6]), "Variant cases with a DataRef cross both ways");

        var switched = Ledger.Methods([new Method.Cash(), new Method.Card("12"), new Method.Wire(new Amount(1, "USD"))]);
        Expect.True(switched.SequenceEqual<Method>([new Method.Card("4111"), new Method.Wire(new Amount(2, "EUR")), new Method.Cash()]), "A list of variants crosses both ways");
        Expect.True(Expect.Throws<ArgumentNullException>(() => Ledger.SwitchMethod(null!)) is not null && Expect.Throws<ArgumentNullException>(() => new Method.Card(null!)) is not null, "A missing variant or case value is rejected");
    }

    // A generic instance is named after its specialize name, such as AmountPage, or after its arguments, such as PageString.
    private static void VerifyGenerics()
    {
        var page = Ledger.Statement(2);
        Expect.True(page.Total == 20 && page.Items.SequenceEqual([new Amount(0, "EUR"), new Amount(1, "EUR")]), "A named generic instance crosses from C++");
        Expect.True(Ledger.CountNames(new PageString(["rent", "tax"], 1)) == 8, "An unnamed generic instance crosses from C#");
        Expect.True(Ledger.Balance(entries: [new Amount(5, "EUR"), new Amount(7, "EUR")]) == 12, "An operation and a parameter take their @csharp.name");
    }

    // A .NET token reaches C++ as a native token, a C# implementation receives a .NET token that native cancellation cancels, and a declared async token also cancels the operation.
    private static async Task VerifyAsyncImplementations()
    {
        var exchange = ServiceRegistry.Get<Exchange>();
        Expect.True(await exchange.QuoteAsync("BRL") == new Amount(520, "BRL"), "An async C# implementation returns a record through native code");
        await exchange.RefreshAsync();
        Expect.True(CSharpExchange.Refreshes == 1, "An async C# implementation without a result runs once");
        Expect.True(await exchange.ConvertAsync(21) == 42, "An async C# implementation returns a number");
        var own = new CSharpExchange();
        Expect.True(await Task.Run(() => Ledger.ConvertWith(own, 5)) == 10, "C++ awaits an async C# implementation passed as a reference");
        Expect.True(await Ledger.Forward(own).ConvertAsync(4) == 8, "A C# implementation returned by C++ still answers its async operations");
        Expect.True(await Task.Run(() => Ledger.StaffWith(own, new CounterTeller())) == "Olá, Ana,Olá, Ana", "C++ awaits a C# async operation that takes a booth and returns tellers");
        Expect.True(Ledger.StampedWith(own) == "late!", "A C# implementation reads the stamp a C++ function returns");
        Expect.True(Ledger.TitledWith(own) == "No. 1,No. 2", "C++ calls the caption a C# implementation returns after the call");
        Expect.True(await Task.Run(() => Ledger.AwaitedWith(own)) == "pacing,lineup,<memo>,-1,2", "C++ owns the C# callbacks async C# operations complete with and lends them one-shot and optional C++ callbacks");
        Expect.True(Ledger.SealedWith(own) == "cxy?axbxtxw!z!-", "C++ and a C# implementation exchange captions inside records, lists and results");
        Expect.True(Ledger.StampedSealsWith(own) == "vxt#mxnxk1k2", "C++ and a C# implementation exchange captions inside variants and maps");
        Expect.True(Ledger.SurveyedWith(own) == "2,<x", "A C# implementation calls C++ callbacks that take and return C# delegates");
        Expect.True(Ledger.RecaptionedWith(own) == "a,[b]", "A C# implementation takes an absent and a present optional C++ caption");
        Expect.True(await Task.Run(() => Ledger.TrackWith(own)) == "1:12", "A C# implementation calls the C++ callback of an async operation from another thread");
        Expect.True(await Task.Run(() => Ledger.ClipWith(own)) == "[clip 0:07][clip 1:17]", "C++ reads DataRef values inside the stream items of a C# async stream");
        // A PolyGlueData is writable only while it is the sole owner of its bytes, so the writes prove the stream released every owner it held for its items.
        foreach (var image in CSharpExchange.Clipped)
        {
            image.Write([1, 1]);
        }

        Expect.True(CSharpExchange.Clipped.Count == 2 && CSharpExchange.Clipped.All(image => image.ToArray().SequenceEqual((byte[])[1, 1])), "The glue keeps no owner of a DataRef a C# async stream sends inside a record");
        Expect.True(await Task.Run(() => Ledger.MountWith(own)) == "dusk mounted:89" && CSharpExchange.Mounted.Count == 2 && CSharpExchange.Mounted[1].ToArray().SequenceEqual((byte[])[8, 9]), "An async C# implementation receives DataRef values inside records and lists and returns one inside an optional record");
        // A PolyGlueData is writable only while it is the sole owner of its bytes, so the write proves the glue released the owner the exchange transferred inside its result.
        var freshPrint = CSharpExchange.FreshPrint;
        freshPrint?.Write([1, 2]);
        Expect.True(freshPrint is not null && freshPrint.ToArray().SequenceEqual((byte[])[1, 2]), "The glue keeps no owner of a DataRef an async C# implementation returns inside a record");
        var scanned = await exchange.ScanAsync(PolyGlueData.Copy([1, 2, 3]));
        Expect.True(scanned.ToArray().SequenceEqual((byte[])[3]), "An async C# implementation receives and returns shared bytes");
        scanned.Dispose();
        GC.Collect();
        GC.WaitForPendingFinalizers();
        Expect.True(await WrittenAlone(CSharpExchange.Scanned!), "The exchange owns its image alone once the caller and the provider glue release theirs");

        var ticks = new List<int>();

        await foreach (var tick in await exchange.TicksAsync(3))
        {
            ticks.Add(tick);
        }

        Expect.True(ticks.SequenceEqual([10, 20, 30]), "An async C# implementation produces a stream that C# reads through native code");

        var refused = await Expect.ThrowsAsync<PolyGlueException>(() => exchange.ConvertAsync(-1));
        Expect.True(refused.Status == PolyGlueStatus.InvalidArgument && refused.Message.EndsWith("The C# implementation failed", StringComparison.Ordinal), "A failure of an async C# implementation keeps its status and carries its details");

        using var leaving = new CancellationTokenSource();
        var waiting = exchange.WaitAsync("EUR", leaving.Token);
        leaving.CancelAfter(50);
        Expect.True(await Expect.ThrowsAsync<OperationCanceledException>(() => waiting) is not null, "Cancelling the caller's token cancels the async call");
        await CSharpExchange.Stopped.Task.WaitAsync(TimeSpan.FromSeconds(10));

        using var holding = new CancellationTokenSource();
        var held = exchange.HoldAsync(holding.Token);
        holding.CancelAfter(50);
        Expect.True(await Expect.ThrowsAsync<OperationCanceledException>(() => held) is not null, "A declared token cancels an async C# implementation");
        ServiceRegistry.Clear<Exchange>();
    }

    private static async Task VerifyCancellation()
    {
        using var source = new CancellationTokenSource();
        source.CancelAfter(50);
        Expect.True(Ledger.WaitCancelled(source.Token), "A .NET token cancelled during the call cancels the native token C++ observes");
        var early = Expect.Throws<PolyGlueException>(() => Ledger.WaitCancelled(source.Token));
        Expect.True(early.Status == PolyGlueStatus.Cancelled, "A token cancelled before the call stops it before C++ runs");
        Expect.True(Ledger.Guard(), "A C# implementation sees the native token cancelled during its call");

        var bank = Bank.Create();
        using var holding = new CancellationTokenSource();
        var held = bank.HoldAsync(holding.Token);
        Expect.True(!bank.HeldCancelled(), "The held request's token starts uncancelled");
        holding.Cancel();
        Expect.True(bank.HeldCancelled(), "Cancelling the declared .NET token cancels the native token C++ holds");
        Expect.True(await Expect.ThrowsAsync<OperationCanceledException>(() => held) is not null, "Cancelling the declared token also cancels the async operation");

        // The thread that started a request ends before the request does.
        using var leaving = new CancellationTokenSource();
        var left = Task.FromResult("");
        var starter = new Thread(() => left = bank.HoldAsync(leaving.Token));
        starter.Start();
        starter.Join();
        Expect.True(!left.IsCompleted, "A request outlives the thread that started it");
        leaving.Cancel();
        Expect.True(await Expect.ThrowsAsync<OperationCanceledException>(() => left) is not null, "A request ends after the thread that started it ended");

        var untouched = Bank.Create();
        Expect.True(await Expect.ThrowsAsync<OperationCanceledException>(() => untouched.HoldAsync(holding.Token)) is not null && !untouched.HeldCancelled(), "An async call whose token is already cancelled never enters C++");
    }

    // A derived interface extends its base in C#, a received reference becomes the most derived type its provider supports, and C# objects bind as the most derived interface they implement.
    private static void VerifyInheritance()
    {
        var loan = Ledger.Loan();
        Expect.True(loan is Loan { } held && held.Owed() == 500 && loan.Name() == "loan", "A C++ loan received as an account is the Loan class");
        var savings = Ledger.Savings();
        Expect.True(savings.Name() == "cpp savings" && savings.Earn(5) == 10, "A C++ savings account answers its own and its inherited calls");
        Expect.True(savings.Name(true) == "cpp savings account" && Ledger.Title(savings) == "cpp savings account" && Ledger.Title(new CSharpSavings()) == "csharp savings account", "An overload of an inherited operation crosses both ways");
        Expect.True(Ledger.Describe(savings) == "cpp savings earned 200" && Ledger.Describe(loan) == "loan", "A received reference passed back as an account keeps its provider");
        Expect.True(Ledger.Describe(new CSharpSavings()) == "csharp savings earned 300" && Ledger.Describe(new PettyAccount()) == "petty", "A C# savings account passed as an account casts down in C++");

        ServiceRegistry.Set<Account>(new CSharpSavings());
        Expect.True(Ledger.DescribeService() == "csharp savings earned 300", "A C# savings account stored in the account slot casts down in C++");
        ServiceRegistry.Set<Account>(savings);
        Expect.True(Ledger.DescribeService() == "cpp savings earned 200", "A received savings account stored in the account slot keeps its provider");
        ServiceRegistry.Clear<Account>();

        var till = Ledger.Till();
        Expect.True(till is Till opened && opened.Open() == "open" && till.Count() == 3, "A C++ till received as a drawer is the Till class");
        Expect.True(Drawer.Create() is not Till && Drawer.Create().Count() == 2 && Till.Install().Open() == "open", "A plain drawer stays a drawer, and each class keeps its own factory");
    }

    // Interfaces with async operations inherit: a derived reference runs the async operations it inherits, and a derived C# implementation keeps its view when it crosses or is stored as a base.
    private static async Task VerifyAsyncInheritance()
    {
        var wallet = Ledger.SmartWallet();
        Expect.True(await wallet.PayAsync(100) == 75 && await wallet.ReceiptAsync() == "paid" && wallet.Cards() == 3, "A C++ smart wallet runs its own and its inherited async operations");
        Expect.True(Ledger.Wallet() is SmartWallet { } received && received.Cards() == 3, "A C++ smart wallet returned as a wallet is the SmartWallet class");
        Expect.True(Ledger.IsSmartWallet(new CSharpSmartWallet()), "A C# smart wallet passed as a wallet binds as a smart wallet");

        ServiceRegistry.Set<Wallet>(new CSharpSmartWallet());
        Expect.True(Ledger.WalletCards() == 2 && await ServiceRegistry.Get<Wallet>().PayAsync(100) == 90, "A C# smart wallet stored as a wallet keeps its cards and runs the payment it inherits");
        ServiceRegistry.Clear<Wallet>();

        Expect.True(Ledger.IsTrust(new CSharpTrust()) && !Ledger.IsTrust(new PettyAccount()), "A C# trust passed as an account binds as a trust");
        ServiceRegistry.Set<Account>(new CSharpTrust());
        Expect.True(Ledger.IsTrust(ServiceRegistry.Get<Account>()), "A C# trust stored as an account keeps its trust view");
        ServiceRegistry.Clear<Account>();

        Rate[] rates = [new Rate("EUR/BRL", 5400, Quote.Spot), new Rate("USD/BRL", 5000, Quote.Forward)];
        var board = Ledger.Keep(new CSharpBoard(rates));
        Expect.True(board.City() == "Curitiba" && board.Stock(null).SequenceEqual(rates) && board.Stock(rates[1]).SequenceEqual(rates[1..]), "Inherited operations carry an optional rate and a list of the rates module");
        Expect.True(board.Named(new Dictionary<string, Rate> { ["a"] = rates[0] }).Value.SequenceEqual(rates[..1]) && board.Named(new Dictionary<string, Rate>()).Error == "empty", "An inherited operation carries a map and a result of the rates module");
        var updates = new List<Rate>();

        await foreach (var rate in board.Updates())
        {
            updates.Add(rate);
        }

        Expect.True(updates.SequenceEqual(rates), "An inherited operation returns a stream of the rates module");
    }

    // Interface references cross inside records, optionals, results and variants, adopted by a caller and retained and transferred by a C# implementation.
    private static void VerifyHeldReferences()
    {
        var branch = Ledger.Branch();
        Expect.True(branch.Vault.Earn(5) == 10 && branch.Loan is Loan { } loan && loan.Owed() == 500 && branch.Drawer.Value.Count() == 2, "A C++ branch hands C# every reference it holds");
        Expect.True(Ledger.Audit(branch) == "main cpp savings 200 loan 2", "A received branch passed back keeps its providers");

        var lent = new Branch("side", new CSharpSavings(), null, PolyGlueResult<Drawer, Refusal>.Failure(Refusal.Overdrawn));
        Expect.True(Ledger.Audit(lent) == "side csharp savings 300 none refused", "A C# branch lends its own implementation, an absent loan and a failed drawer");
        Expect.True(Ledger.Audit(new Branch("side", lent.Vault, new PettyAccount(), PolyGlueResult<Drawer, Refusal>.Success(Drawer.Create()))) == "side csharp savings 300 petty 2", "A present loan and a drawer cross inside an optional and a result");

        Expect.True(Ledger.Reach(new Holder.Person(new PettyAccount())) is Holder.Person { Value: var account } && account.Name() == "petty", "A C# account crosses inside a variant both ways");
        Expect.True(Ledger.Reach(new Holder.Nobody()) is Holder.Person { Value: Loan }, "A C++ loan arrives inside a variant as the Loan class");

        ServiceRegistry.Set<Auditor>(new CountingAuditor());
        Expect.True(Ledger.InspectBranch() == "main inspected cpp savings 200 csharp savings 2", "A C# implementation retains the references it receives and transfers those it returns");
        Expect.True(Ledger.RosterTeam() == "loan,cpp savings,petty,", "A C# implementation retains a list of references and returns one");

        var accounts = Ledger.Accounts();
        Expect.True(accounts.Count == 2 && accounts[0] is Loan && accounts[1] is Savings, "A list of C++ accounts reaches C# as their most derived classes");
        var named = new Dictionary<string, Account> { ["mine"] = new PettyAccount(), ["theirs"] = accounts[0] };
        Expect.True(Ledger.Roster([.. accounts, new CSharpSavings()], named) == "loan,cpp savings,csharp savings,mine=petty,theirs=loan,", "C# lends references inside a list and a map");
        ServiceRegistry.Clear<Auditor>();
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

    private static void VerifyCallbacks()
    {
        var scheduler = Scheduler.Create();
        var seen = new List<int>();
        Expect.True(scheduler.Run(5, (done, total) => { seen.Add(done); return done < 3; }) == 2 && seen.SequenceEqual([1, 2, 3]), "A scoped C# function runs during the call and can stop it");
        Expect.True(scheduler.Run(3, (_, _) => scheduler.Run(2, (_, _) => true) == 2) == 3, "A C# function calls C++ again with a function of its own");
        scheduler.Keep((done, total) => done == 7);
        Expect.True(scheduler.Fire(7) && !scheduler.Fire(1), "A retained C# function stays callable after its call");
        Expect.True(scheduler.Once(title => title.ToUpperInvariant(), "sea") == "SEA", "A one-shot C# function runs once");
        scheduler.Escape((done, total) => true);
        Expect.True(scheduler.Late() == (int)PolyGlueStatus.StaleHandle, "A scoped function kept past its call is stale");
        Stamp? inspected = null;
        Expect.True(scheduler.Inspect(stamp => { inspected = stamp; return stamp.Mark(); }) == "paid" && inspected?.Mark() == "paid", "A C# function receives a C++ stamp and keeps it after the call");
        Expect.True(scheduler.Carve(text => new CSharpStamp(text + "?")) == "void?", "C++ reads the C# stamp a C# function returns");
        Expect.True(scheduler.Survey(4, (count, progress) => Enumerable.Range(1, count).Count(done => progress(done, count))) == 3, "A C# delegate receives a C++ progress callback and calls it");
        Expect.True(scheduler.Brand(prefix => title => prefix + title) == "#a#b", "C++ calls the caption a C# delegate returns");
        Expect.True(scheduler.Seal(new Envelope("csharp", title => title + "!", null)) == "a!" && scheduler.Reseal("z") == "z!", "C++ keeps a C# caption inside an envelope after the call");
        var envelope = scheduler.Envelope("#");
        Expect.True(envelope.Caption("x") == "#x" && envelope.Spare?.Invoke("y") == "y?", "C# calls the C++ captions inside a returned envelope");
        Expect.True(scheduler.Stack([title => "1" + title, title => "2" + title]) == "1x2x", "C++ calls a list of C# captions");
        var captions = scheduler.Captions(["a", "b"]);
        Expect.True(captions.Count == 2 && captions[0]("x") == "ax" && captions[1]("x") == "bx", "C# calls a returned list of C++ captions");
        var attempted = scheduler.Attempt("t");
        Expect.True(attempted.IsSuccess && attempted.Value("x") == "tx" && !scheduler.Attempt("").IsSuccess, "C# calls a C++ caption inside a result");
        Expect.True(scheduler.Maybe(3, null) == -1 && scheduler.Maybe(3, (done, total) => done != 2) == 2, "C# passes an absent and a present optional progress callback");
        Expect.True(scheduler.Stamp(new Seal.Plain("p")) == "p" && scheduler.Stamp(new Seal.Spare(null)) == "-" && scheduler.Stamp(new Seal.Many([title => "1" + title, title => "2" + title])) == "1x2x", "C++ reads C# captions in variant cases");
        Expect.True(scheduler.Stamp(new Seal.Captioned(title => title + "!")) == "a!" && scheduler.Restamp("z") == "z!", "C++ keeps a C# caption inside a variant after the call");
        Expect.True(scheduler.SealOf("#") is Seal.Captioned sealOf && sealOf.Value("x") == "#x", "C# calls the C++ caption inside a returned variant");
        Expect.True(scheduler.Board(new Dictionary<string, Caption> { ["b"] = title => title + "2", ["a"] = title => title + "1" }) == "a1b2", "C++ calls a map of C# captions");
        var boards = scheduler.Boards(["m", "n"]);
        Expect.True(boards.Count == 2 && boards["m"]("x") == "mx" && boards["n"]("x") == "nx", "C# calls a returned map of C++ captions");
        var pace = scheduler.Pacer(2);
        Expect.True(pace(1, 3) && !pace(2, 3), "C# calls the progress callback C++ returns after the call");
        var failed = Expect.Throws<PolyGlueException>(() => scheduler.Run(1, (done, total) => throw new InvalidOperationException("broken")));
        Expect.True(failed.Status == PolyGlueStatus.ProviderFailed, "An exception in a C# function fails the call");

        ServiceRegistry.Set<Auditor>(new CountingAuditor());
        Expect.True(Ledger.Framed("sea") == "<sea>", "A C# implementation calls a scoped C++ function during its call");
        Expect.True(CountingAuditor.Followed is { } followed && followed(4, 4) && !followed(1, 4), "A C# implementation keeps a retained C++ function");
        var stale = Expect.Throws<PolyGlueException>(() => CountingAuditor.Peeked!(1, 1));
        Expect.True(stale.Status == PolyGlueStatus.StaleHandle, "A scoped C++ function kept past its call is stale");
        ServiceRegistry.Clear<Auditor>();
    }

    // Closing detaches C# alone, and the next implementation attaches it again.
    private static void VerifyDetach()
    {
        var signals = 0;
        using var observation = ServiceRegistry.Observe<Clock>(() => signals++);
        ServiceRegistry.Set<Clock>(new FixedClock(1));
        var scheduler = Scheduler.Create();
        scheduler.Keep((_, _) => true);
        var pending = Expect.Throws<PolyGlueException>(() => ServiceRegistry.Close(TimeSpan.FromMilliseconds(10)));
        Expect.True(pending.Status == PolyGlueStatus.DrainPending && !ServiceRegistry.Contains<Clock>(), "C# clears its services and cannot detach while C++ holds its function");
        scheduler.Dispose();
        // The collector releases the references that earlier checks held to C# objects.
        GC.Collect();
        GC.WaitForPendingFinalizers();
        ServiceRegistry.Close(TimeSpan.FromSeconds(10));

        var seen = signals;
        ServiceRegistry.Set<Clock>(new FixedClock(2));
        Expect.True(signals == seen && ServiceRegistry.Contains<Clock>(), "The closed observation is silent, and the next implementation attaches C# again");
        ServiceRegistry.Clear<Clock>();
    }

    // Waits until no C++ payment stream produces. A stream nobody refers to ends only when the collector runs.
    private static async Task<bool> TickerStopped()
    {
        for (var attempt = 0; attempt < 1000 && Ticker.Running() != 0; attempt++)
        {
            GC.Collect();
            await Task.Delay(1);
        }

        return Ticker.Running() == 0;
    }

    // The stream lives only in this method, so nothing refers to it once the method returns.
    [MethodImpl(MethodImplOptions.NoInlining)]
    private static void DropPayments(Ticker ticker)
    {
        ticker.Payments(1000);
        Expect.True(Ticker.Running() == 1, "A stream nobody read has a producer");
    }

    // C# reads C++ streams with await foreach, one item at a time, and a loop that stops early stops its producer.
    // Completing an async call wakes the caller before the provider glue releases the owner the C# implementation transferred, so the release can follow the caller's dispose by a moment.
    private static async Task<bool> WrittenAlone(PolyGlueData image)
    {
        for (var attempt = 0; attempt < 1000; attempt++)
        {
            try
            {
                image.Write([4]);
                return true;
            }
            catch (PolyGlueException error) when (error.Status == PolyGlueStatus.InvalidState)
            {
                await Task.Delay(1);
            }
        }

        return false;
    }

    private static async Task VerifyStreams()
    {
        var ticker = Ticker.Create();
        var payments = new List<Amount>();

        await foreach (var payment in ticker.Payments(3))
        {
            payments.Add(payment);
        }

        Expect.True(payments.SequenceEqual([new Amount(0, "BRL"), new Amount(100, "BRL"), new Amount(200, "BRL")]), "A stream of records arrives in order");
        var payees = new List<string>();

        await foreach (var payee in ticker.Payees())
        {
            payees.Add(payee);
        }

        Expect.True(payees.SequenceEqual(["market", "", "café"]), "A stream of text keeps empty and non-ASCII items");
        var accounts = new List<Account>();
        var scans = new List<PolyGlueData>();

        await foreach (var account in ticker.Accounts())
        {
            accounts.Add(account);
        }

        await foreach (var scan in ticker.Scans())
        {
            scans.Add(scan);
        }

        var prints = new List<Attachment>();

        await foreach (var print in ticker.Prints())
        {
            prints.Add(print);
        }

        Expect.True(prints.Count == 2 && prints[1].Title == "print 1" && prints[1].Image.ToArray().SequenceEqual((byte[])[1, 9]), "C# reads DataRef values inside the stream items of a C++ stream");

        Expect.True(accounts.Count == 2 && accounts.All(account => account.Name() == "loan"), "A stream of interface references hands C# references it keeps after each item");
        Expect.True(scans.Count == 2 && scans[1].ToArray().SequenceEqual((byte[])[2, 2]), "A stream of shared bytes hands C# buffers it keeps after each item");
        var replayed = new List<int>();

        await foreach (var item in await ticker.ReplayAsync(3))
        {
            replayed.Add(item);
        }

        Expect.True(replayed.SequenceEqual([0, 1, 2]), "An async operation returns a stream");
        var steps = new System.Collections.Concurrent.ConcurrentQueue<int>();
        Expect.True(await ticker.SettleAsync(4, (done, total) => { steps.Enqueue(done); return done < 3; }) == 2 && steps.SequenceEqual([1, 2, 3]), "C++ calls a C# callback from a worker thread until an async settlement completes");
        var pacing = await ticker.PacingAsync(2);
        Expect.True(pacing(1, 3) && !pacing(2, 3), "C# owns the progress callback an async C++ operation completes with");
        Expect.True(await ticker.TitleAsync(letter => $"<{letter}>", "note") == "<note>", "C++ calls a one-shot C# caption once from a worker thread");
        Expect.True(await ticker.ProbeAsync(3, null) == -1 && await ticker.ProbeAsync(3, (done, total) => done != 2) == 1, "An async C++ operation calls an optional C# callback from a worker thread");
        Expect.True(await ticker.StackAsync(new Envelope("csharp", letter => letter + "!", null)) == "a!" && ticker.Restack("z") == "z!", "C++ keeps a C# caption inside an envelope an async operation passed");
        var mounted = await ticker.AlbumAsync(new Attachment("noon", PolyGlueData.Copy([4, 5, 6])));
        Expect.True(mounted.Count == 2 && mounted[1].Title == "noon copy" && mounted[0].Image.ToArray().SequenceEqual((byte[])[4, 5, 6]) && mounted[1].Image.ToArray().SequenceEqual((byte[])[5, 6]), "An async C++ operation takes and returns DataRef values inside records and lists");
        var booth = await ticker.SeatAsync([new Booth(new CounterTeller(), 1), new Booth(new CounterTeller(), 2)]);
        Expect.True(booth is not null && booth.Window == 2 && booth.Teller.Greet("Bia") == "Olá, Bia" && await ticker.SeatAsync([]) is null, "Tellers cross inside the list and optional of an async operation");
        var halted = await Expect.ThrowsAsync<PolyGlueException>(async () =>
        {
            await foreach (var item in ticker.Halted())
            {
                throw new InvalidOperationException($"A halted feed has no items, got {item}");
            }
        });
        Expect.True(halted.Status == PolyGlueStatus.ProviderFailed && halted.Message.EndsWith(": The feed broke", StringComparison.Ordinal), "A stream that ends with a failure throws its status and its producer's message");

        var feed = ticker.Payments(1000);

        await foreach (var payment in feed)
        {
            Expect.True(payment == new Amount(0, "BRL"), "The first item of a long stream arrives");
            break;
        }

        Expect.True(await TickerStopped(), "A loop that stops early stops its producer");
        var again = Expect.Throws<PolyGlueException>(() => feed.GetAsyncEnumerator());
        Expect.True(again.Status == PolyGlueStatus.StaleHandle, "A stream is read once");

        using var cancellation = new CancellationTokenSource();
        await Expect.ThrowsAsync<OperationCanceledException>(async () =>
        {
            await foreach (var payment in ticker.Payments(1000).WithCancellation(cancellation.Token))
            {
                cancellation.Cancel();
            }
        });

        Expect.True(await TickerStopped(), "Cancelling the loop's token stops its producer");
        ticker.Payees().Dispose();
        DropPayments(ticker);
        Expect.True(await TickerStopped(), "The collector releases a stream nobody read, which stops its producer");

        ServiceRegistry.Set<Auditor>(new CountingAuditor());
        Expect.True(Ledger.Tallied(3) == "1EUR 2EUR 3EUR end", "C++ reads every amount a C# implementation produces into a stream");
        Expect.True(Ledger.Tallied(-1) == "1EUR INVALID_STATE: The tally lost its books", "A C# producer that fails ends the stream with the status and message of its PolyGlueException");
        Expect.True(Ledger.TallyFirst() == "1", "C++ reads the first amount of a long C# stream");
        await CountingAuditor.TallyStopped.Task.WaitAsync(TimeSpan.FromSeconds(10));
        ServiceRegistry.Clear<Auditor>();
        // The ticker keeps a C# caption, which would stop C# from detaching later.
        ticker.Dispose();
    }

    // C++ reads and writes shared bytes in place, so a call copies nothing, and only filling and reading them from C# copies.
    private static void VerifyBuffers()
    {
        var scanner = Scanner.Create();
        var receipt = PolyGlueData.Copy([1, 2, 3, 250]);
        var copies = PolyGlueData.CopyCount();
        Expect.True(scanner.Checksum(receipt) == 256, "C++ reads a view of the shared bytes");
        scanner.Invert(receipt);
        Expect.True(PolyGlueData.CopyCount() == copies, "Views pass the shared bytes without a copy");
        Expect.True(receipt.ToArray().SequenceEqual((byte[])[254, 253, 252, 5]), "C++ writes the shared bytes in place");

        receipt.Write([9], 1);
        var past = Expect.Throws<PolyGlueException>(() => receipt.Write([0, 0], 3));
        Expect.True(past.Status == PolyGlueStatus.InvalidArgument, "A write past the end fails instead of being cut");
        scanner.Keep(receipt.Slice(1, 2));
        var kept = scanner.Kept();
        Expect.True(kept.Size == 2 && kept.ToArray().SequenceEqual((byte[])[9, 252]), "A kept DataRef shares the bytes of its slice");
        var shared = Expect.Throws<PolyGlueException>(() => receipt.Write([0]));
        Expect.True(shared.Status == PolyGlueStatus.InvalidState, "Shared bytes are read-only while another owner holds them");

        var blank = scanner.Blank(3);
        Expect.True(blank.ToArray().SequenceEqual(new byte[3]), "C++ hands out new zero-filled storage");
        blank.Dispose();
        Expect.Throws<ObjectDisposedException>(() => _ = blank.Size);
        Expect.Throws<ArgumentNullException>(() => scanner.Checksum(null!));

        ServiceRegistry.Set<Auditor>(new CountingAuditor());
        Expect.True(Ledger.AuditReceipt() == "256 7 4 7", "A C# implementation reads and writes the bytes C++ lends and keeps a DataRef C++ hands it");
        var revoked = Expect.Throws<PolyGlueException>(() => _ = CountingAuditor.Weighed!.Size);
        Expect.True(revoked.Status == PolyGlueStatus.StaleHandle, "A view lent to a C# implementation ends with its call");
        Expect.True(Ledger.AuditAttachments() == "3 3 chosen 1 refused dawn:5 noon:7" && CountingAuditor.Shelved!.ToArray().SequenceEqual((byte[])[6]), "Shared bytes cross a C# implementation inside a record, an optional, a list, a Result and a map");
        ServiceRegistry.Clear<Auditor>();
        GC.Collect();
        GC.WaitForPendingFinalizers();
        CountingAuditor.Stamp!.Write([8]);
        Expect.True(CountingAuditor.Stamp.ToArray()[0] == 8, "C++ releases every owner a C# implementation transferred in a list and a Result, so C# owns its bytes alone again");

        var front = PolyGlueData.Copy([1, 2]);
        var bundled = scanner.Bundle(new Attachment("lunch", front), PolyGlueData.Copy([3]));
        Expect.True(bundled.Count == 2 && bundled[0].ToArray().SequenceEqual((byte[])[1, 2]) && bundled[1].ToArray().SequenceEqual((byte[])[3]) && scanner.Bundle(new Attachment("lunch", front), null).Count == 1, "Shared bytes reach C++ inside a record and an optional and come back in a list");
        PolyGlueData? stamped = null;
        var tinted = Scanner.Tint((receipt, stamp) =>
        {
            var offset = stamp.ToArray()[0];
            receipt.Write(receipt.ToArray().Select(value => (byte)(value + offset)).ToArray());
            stamped = stamp;
            return PolyGlueData.Copy([4, 2]);
        });
        Expect.True(tinted == "101112:42", "A C# delegate writes a lent view and hands C++ a DataRef");
        Expect.True(stamped!.ToArray().SequenceEqual((byte[])[9]), "A C# delegate keeps a DataRef after its call");

        var album = scanner.AlbumOf(PolyGlueData.Copy([4]));
        Expect.True(album.Count == 1 && album["receipt"].ToArray().SequenceEqual((byte[])[4]), "A C# caller receives a DataRef inside a map");
        Expect.True(scanner.Pick(bundled, 1).Value.ToArray().SequenceEqual((byte[])[3]) && scanner.Pick(bundled, 5) == PolyGlueResult<PolyGlueData, Refusal>.Failure(Refusal.Overdrawn), "Shared bytes cross C++ in a list and return in a Result");
    }

    // Records and variants compare by content, also when they hold bytes, lists, sets, maps and floats.
    private static void VerifyEquality()
    {
        Entry Lunch(double rate, byte last) => new("lunch", new Amount(1, "BRL"), Kind.Expense, Marks.Starred, null, new byte[] { 1, last }, rate, 2);
        Expect.True(Lunch(0.5, 7) == Lunch(0.5, 7) && Lunch(0.5, 7).GetHashCode() == Lunch(0.5, 7).GetHashCode() && Lunch(0.5, 7) != Lunch(0.5, 8), "Records compare their bytes by content");
        Expect.True(Lunch(double.NaN, 7) == Lunch(-double.NaN, 7) && Lunch(double.NaN, 7).GetHashCode() == Lunch(-double.NaN, 7).GetHashCode() && Lunch(0.0, 7) != Lunch(-0.0, 7), "All NaN values are equal and +0 differs from -0");

        Budget Month(string[] tags, string[] names, float rate) => new([1, 2], [true], [rate], [Kind.Income], ["ana"], [new byte[] { 3 }], [new Amount(1, "BRL")], new short[] { 4 }, new HashSet<string>(tags), names.ToDictionary(name => name, name => name.Length), [["a"], ["b", "c"]]);
        var month = Month(["x", "y"], ["rent", "tax"], float.NaN);
        var same = Month(["y", "x"], ["tax", "rent"], float.NaN);
        Expect.True(month == same && month.GetHashCode() == same.GetHashCode(), "Sets and maps compare regardless of order, and lists of floats follow the float rule");
        Expect.True(month != Month(["x", "z"], ["rent", "tax"], float.NaN) && month != Month(["x", "y"], ["rent", "fee"], float.NaN) && month != Month(["x", "y"], ["rent", "tax"], 1), "A different set, map or list makes the records differ");

        Transfer Sent(int first) => new(PolyGlueResult<string, Refusal>.Success("ok"), [PolyGlueResult<int, string>.Success(first), PolyGlueResult<int, string>.Failure("late")], null);
        Expect.True(Sent(1) == Sent(1) && Sent(1).GetHashCode() == Sent(1).GetHashCode() && Sent(1) != Sent(2), "Lists of results compare by content");

        var kept = PolyGlueData.Copy([1]);
        Expect.True(new Seal.Plain("a") == new Seal.Plain("a") && new Attachment("a", kept) == new Attachment("a", kept) && new Attachment("a", kept) != new Attachment("a", PolyGlueData.Copy([1])), "A variant compares its payload, and a record keeps the identity of the buffer it holds");
    }

    // Names that C# would confuse with a parameter, a property or a nested type reach C++ and back.
    private static void VerifyNames()
    {
        Expect.True(Ledger.Memo(new Memo()).Text is null && Ledger.Memo(new Memo("hi")).Text == "hi", "A record with one optional field has a constructor without arguments");
        var ticket = Ledger.Ticket(new Ticket("a"), new Price.Amount(new Amount(5, "BRL")));
        Expect.True(ticket.id == "a5" && ticket.Kind == Kind.Expense && Ledger.Ticket(ticket, new Price.Free()).id == "a5free", "A field and a case may repeat the name of a type");
        var till = Till.Install();
        var weak = Till.Weaken(till);
        Expect.True(Ledger.OpenTill(weak) == till.Open(), "C# weakens an interface that extends another one");
        till.Dispose();
        Expect.True(Ledger.OpenTill(weak) == "gone", "A weak till locks to null in C++ once its owner is disposed");
    }

    // A reference that was disposed never reaches a service slot, where its freed native slot could already name another object.
    private static void VerifyDisposedService()
    {
        var savings = Ledger.Savings();
        ((IDisposable)savings).Dispose();
        Expect.Throws<ObjectDisposedException>(() => ServiceRegistry.Set<Savings>(savings));
        Expect.True(!ServiceRegistry.Contains<Savings>(), "A disposed reference leaves the service slot empty");
    }

    // A delegate reaches native code as it is: only the delegate C++ itself handed over goes back as the C++ callback.
    private static void VerifyCombinedCallbacks()
    {
        var scheduler = Scheduler.Create();
        var native = scheduler.Captions(["<"])[0];
        var heard = new List<string>();
        Caption listening = title =>
        {
            heard.Add(title);
            return title;
        };
        Expect.True(scheduler.Stack([native]).Length > 0 && scheduler.Stack([listening + native]) == scheduler.Stack([native]) && heard.Count == 1, "A combined delegate calls every one of its handlers");
        scheduler.Seal(new Envelope("csharp", title => title + "!", null));
        Expect.True(scheduler.Once(scheduler.Reseal, "z") == scheduler.Reseal("z"), "A method of a C++ object works as a callback");
        scheduler.Dispose();
    }

    // A result that fails halfway releases the references it already holds, in both directions.
    private static async Task VerifyFailedResults()
    {
        ServiceRegistry.Set<Auditor>(new CountingAuditor());
        var auditor = ServiceRegistry.Get<Auditor>();
        Expect.Throws<PolyGlueException>(() => auditor.Attach(new Attachment("torn", PolyGlueData.Copy([1])), null));
        CountingAuditor.Stamp!.Write([3]);
        Expect.True(CountingAuditor.Stamp.ToArray()[0] == 3, "A C# result that fails halfway leaves C++ no owner of its buffers");
        ServiceRegistry.Clear<Auditor>();

        var exchange = Ledger.Forward(new CSharpExchange());
        await Expect.ThrowsAsync<PolyGlueException>(() => exchange.LineupAsync([""]));
        Expect.True(await Forgotten(), "An async C# result that fails halfway leaves C++ no owner of its callbacks");

        // The app's adapter refuses a negative period, so C# cannot read the rental and never reaches its image.
        var image = PolyGlueData.Copy([1]);
        var scanner = Scanner.Create();
        var ticker = Ticker.Create();
        var kept = scanner.Rent(image, 3);
        Expect.True(kept.Period == new RentalPeriod(3) && Expect.Throws<PolyGlueException>(() => image.Write([2])).Status == PolyGlueStatus.InvalidState, "A rental C# reads shares its image");
        kept.Image.Dispose();
        var refused = Expect.Throws<PolyGlueException>(() => scanner.Rent(image, -1));
        Expect.True(refused.Status == PolyGlueStatus.ConversionFailed && refused.Message.EndsWith("The rental ended before it started", StringComparison.Ordinal), "A result C# cannot read fails with its reason");
        Expect.True(await WrittenAlone(image), "A result that C# cannot read releases the references it holds");
        var late = await Expect.ThrowsAsync<PolyGlueException>(() => ticker.RentLaterAsync(image, -1));
        Expect.True(late.Status == refused.Status && late.Message == refused.Message, "An async result C# cannot read fails like a synchronous one");
        Expect.True(await WrittenAlone(image), "An async result that C# cannot read releases the references it holds");
        ticker.Dispose();

        var clipped = await Expect.ThrowsAsync<PolyGlueException>(async () =>
        {
            await foreach (var clipping in await exchange.ClippingsAsync(-1))
            {
                throw new InvalidOperationException($"Received {clipping.Title}");
            }
        });
        Expect.True(clipped.Status == PolyGlueStatus.ProviderFailed && clipped.Message.EndsWith("The text holds an unpaired surrogate", StringComparison.Ordinal), "A stream item that cannot be sent fails its producer with the reason");
    }

    // Waits until the collector frees the caption of the torn lineup, which it cannot do while native code holds it.
    private static async Task<bool> Forgotten()
    {
        for (var attempt = 0; attempt < 200; attempt++)
        {
            GC.Collect();
            GC.WaitForPendingFinalizers();

            if (!CSharpExchange.Torn!.TryGetTarget(out _))
            {
                return true;
            }

            await Task.Delay(5);
        }

        return false;
    }

    // A reader that leaves stops an iterator that waits for its own source.
    private static async Task VerifyQuietStream()
    {
        ServiceRegistry.Set<Auditor>(new CountingAuditor());

        await foreach (var amount in ServiceRegistry.Get<Auditor>().Tally(int.MaxValue))
        {
            Expect.True(amount == new Amount(1, "EUR"), "The first amount of a quiet tally arrives");
            break;
        }

        await CountingAuditor.WaitStopped.Task.WaitAsync(TimeSpan.FromSeconds(10));
        ServiceRegistry.Clear<Auditor>();
    }

    // A weak reference never keeps its scanner alive. C++ keeps one, a C# implementation receives and returns one, directly and inside a record and an optional, and every copy locks to null once the last owner is disposed.
    private static async Task VerifyWeakReferencesAsync()
    {
        var scanner = Scanner.Create();
        var keeper = Scanner.Create();
        var weak = Scanner.Weaken(scanner);
        Expect.True(!weak.IsEmpty && Live(weak), "C# weakens a scanner that C++ implements");
        keeper.Remember(weak);
        Expect.True(Live(keeper.Recall()), "C++ keeps a weak reference C# passed and returns a copy");
        var spotter = new CSharpSpotter();
        Expect.True(keeper.Recognize(spotter, weak) == "live", "A C# implementation receives and returns a weak reference");

        var other = Scanner.Create();
        scanner.Keep(PolyGlueData.Copy([1]));
        other.Keep(PolyGlueData.Copy([2]));
        var backup = Scanner.Weaken(other);
        var sighted = keeper.Resight(new Sighting("door", weak, backup));
        Expect.True(sighted.Name == "door!" && KeptBy(sighted.Target) == 1 && sighted.Backup is not null && KeptBy(sighted.Backup) == 2, "A weak reference crosses inside a record and an optional");
        Expect.True(keeper.Resight(new Sighting("gate", weak, null)).Backup is null, "An absent optional weak reference crosses as null");
        var relayed = keeper.RelaySighting(spotter, new Sighting("hall", weak, backup));
        Expect.True(relayed.Name == "hall redirected" && KeptBy(relayed.Target) == 2 && relayed.Backup is not null && KeptBy(relayed.Backup) == 1, "A C# implementation receives and returns weak references inside values");

        // A list, a map and a result of weak references cross into C++ and into the C# spotter, and every copy stays weak.
        var roster = keeper.Roster(spotter, [weak, backup], new Dictionary<string, PolyGlueWeakRef<Scanner>> { ["attic"] = weak, ["barn"] = backup, ["oak"] = backup });
        Expect.True(roster.Select(KeptBy).SequenceEqual([1, 2, 1, 1, 2]), "Lists, maps and results of weak references cross both ways");
        var named = new Dictionary<string, PolyGlueWeakRef<Scanner>> { ["attic"] = weak };
        var occupant = keeper.Occupant(named, "attic");
        Expect.True(occupant.IsSuccess && KeptBy(occupant.Value) == 1, "A result holds a weak reference");
        Expect.True(keeper.Occupant(named, "cellar").Error == "cellar is empty", "A result fails without a weak reference");
        // A record carries weak references in a list, a map and a result, into C++ and into the C# spotter.
        var crowd = new Crowd([weak, backup], named, PolyGlueResult<PolyGlueWeakRef<Scanner>, string>.Success(backup));
        Crowd[] crowds = [keeper.Regroup(crowd), keeper.RelayCrowd(spotter, crowd)];
        Expect.True(crowds.All(regrouped => regrouped.Members.Select(KeptBy).SequenceEqual([2, 1]) && KeptBy(regrouped.Rooms["attic"]) == 1 && regrouped.Lead.IsSuccess && KeptBy(regrouped.Lead.Value) == 2), "A record holds weak references in a list, a map and a result");
        // Weak references cross async operations directly and inside records, into C++ and into the async operation of the C# spotter.
        var ticker = Ticker.Create();
        var noticed = await ticker.NoticeLaterAsync(weak);
        Crowd[] later = [await ticker.RegroupLaterAsync(weak, crowd), await ticker.RelayLaterAsync(spotter, weak, crowd)];
        Expect.True(KeptBy(noticed) == 1 && later.All(regrouped => regrouped.Members.Select(KeptBy).SequenceEqual([2, 1]) && KeptBy(regrouped.Rooms["attic"]) == 1 && regrouped.Lead.IsSuccess && KeptBy(regrouped.Lead.Value) == 1), "Weak references cross async operations both ways");
        // Weak references cross streams directly and inside records, from C++ and from the streams of the C# spotter through C++.
        List<PolyGlueWeakRef<Scanner>> streamed = [.. await ticker.Members(crowd).ToListAsync(), .. await ticker.RelayMembers(spotter, crowd).ToListAsync()];
        List<Crowd> streamedCrowds = [.. await ticker.Crowds(crowd).ToListAsync(), .. await ticker.RelayCrowds(spotter, crowd).ToListAsync()];
        Expect.True(streamed.Select(KeptBy).SequenceEqual([1, 2, 1, 2]) && streamedCrowds.Select(item => string.Join(",", item.Members.Select(KeptBy))).SequenceEqual(["1,2", "1,2", "2,1"]), "Weak references cross streams both ways");

        other.Dispose();
        Expect.True(keeper.Roster(spotter, [weak, backup], new Dictionary<string, PolyGlueWeakRef<Scanner>>()).Select(KeptBy).SequenceEqual([1, 1]), "A disposed scanner drops out of the roster");
        scanner.Dispose();
        Expect.True(!roster.Any(Live) && !Live(occupant.Value), "Weak references in lists and results lock to null once the last owner is disposed");
        Expect.True(crowds.Concat(later).Concat(streamedCrowds).All(regrouped => !regrouped.Members.Any(Live) && !regrouped.Rooms.Values.Any(Live)) && !Live(noticed) && !streamed.Any(Live), "Weak references a record holds lock to null once the last owner is disposed");
        Expect.True(!Live(weak) && !Live(keeper.Recall()) && !Live(sighted.Target) && !Live(relayed.Target), "Every weak copy locks to null once the last owner is disposed");
        Expect.True(spotter.Noticed is not null && !Live(spotter.Noticed) && keeper.Recognize(spotter, weak) == "gone", "A weak reference a C# implementation kept locks to null too");
    }

    // Locks a weak scanner and reads the first byte of the receipt it keeps, which tells the scanners apart, disposing the strong reference at once.
    private static int KeptBy(PolyGlueWeakRef<Scanner> weak)
    {
        var locked = weak.Lock();

        if (locked is null)
        {
            return -1;
        }

        var first = locked.Kept().ToArray()[0];
        locked.Dispose();
        return first;
    }

    // Locks a weak scanner and disposes the strong reference at once, so the check never keeps the scanner alive.
    private static bool Live(PolyGlueWeakRef<Scanner> weak)
    {
        var locked = weak.Lock();

        if (locked is null)
        {
            return false;
        }

        locked.Dispose();
        return true;
    }

    private static void VerifyImports()
    {
        var spot = Ledger.Spot("BRL/EUR");
        Expect.True(spot == new Rate("BRL/EUR", 1800, Quote.Spot), "A record of an imported module reaches C#");
        Expect.True(Ledger.Convert(10_000, spot) == 1800 && Converter.Create().Convert(20_000, spot) == 3600, "C# passes an imported record and calls an imported interface");
        Expect.True(Ledger.Quotes([spot, new Rate("USD/BRL", 5400, Quote.Forward)]).SequenceEqual([Quote.Spot, Quote.Forward]), "Lists of imported records and enums cross both ways");
        Expect.True(Ledger.Visit(new Score(80, 2)) == new Score(80, 3), "A generic instance the rates module owns keeps its specialize name in the importing module");
        TallyAmount recounted = Ledger.Recount(new TallyAmount(new Amount(120, "EUR"), 4));
        Expect.True(recounted.Visits == 5 && recounted.Value == new Amount(120, "EUR"), "The ledger creates an instance of the rates module's generic record");
        TallyOptionalAmount last = Ledger.Latest(new TallyListAmount(new[] { new Amount(80, "BRL"), new Amount(120, "EUR") }, 2));
        Expect.True(last.Visits == 2 && last.Value == new Amount(120, "EUR"), "Instances over a list and an optional of records cross from C#");
        Expect.True(Ledger.Latest(new TallyListAmount(Array.Empty<Amount>(), 0)).Value is null, "An empty history has no latest amount");
        Expect.True(Ledger.Ask(new CSharpRateSource(), "USD/BRL") == 5400, "C++ calls a C# implementation of an imported interface");
        TallyRateSource relayed = Ledger.Relay(new TallyRateSource(new CSharpRateSource(), 1));
        Expect.True(relayed.Visits == 2 && relayed.Value.Current("EUR/BRL").Basis == 5400, "An instance over an interface reference carries a C# rate source through C++");
        TallyDataRef stamped = Ledger.Stamp(new TallyDataRef(PolyGlueData.Copy([1, 2, 3]), 1));
        Expect.True(stamped.Visits == 2 && stamped.Value.ToArray().SequenceEqual(new byte[] { 1, 2, 3 }), "An instance over a DataRef carries C# bytes through C++");

        var spotSource = Ledger.SpotSource();
        Expect.True(spotSource.Spread() == 7 && Ledger.SpreadOf(spotSource) == 7, "A C++ spot source of the ledger crosses as the rates source and keeps its spread");
        Expect.True(Ledger.SpreadOf(new CSharpSpotSource()) == 3 && Ledger.SpreadOf(new CSharpRateSource()) == -1, "A C# spot source keeps its spread when it crosses as the rates source, and a plain source has none");
        Expect.True(Ledger.Resend(spotSource) is SpotSource { } resent && resent.Spread() == 7 && Ledger.Resend(new CSharpRateSource()) is not SpotSource, "A source returned as the rates base is the ledger's spot source only when it is one");
        ServiceRegistry.Set<RateSource>(new CSharpSpotSource());
        Expect.True(ServiceRegistry.Get<RateSource>() is SpotSource { } stored && stored.Spread() == 3 && Ledger.SpreadOf(ServiceRegistry.Get<RateSource>()) == 3, "A C# spot source stored in the rates slot keeps its spread");
        ServiceRegistry.Clear<RateSource>();
        var feed = Ledger.Feed();
        Expect.True(feed.Latency() == 90 && feed is LiveFeed { } live && live.Ticks() == 220, "A C++ live feed received as the rates feed is the ledger's live feed");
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

        var changes = 0;
        var observation = ServiceRegistry.Observe<Clock>(() => changes++);
        Expect.True(changes == 1, "An observer hears once when it starts");
        ServiceRegistry.Set<Clock>(new FixedClock(3));
        ServiceRegistry.Notify<Clock>();
        Ledger.AnnounceClock();
        ServiceRegistry.Clear<Clock>();
        Expect.True(changes == 5, "An observer hears every set, notify and clear, including a notify from C++");
        observation.Dispose();
        ServiceRegistry.Set<Clock>(new FixedClock(4));
        Expect.True(changes == 5, "A disposed observation hears nothing more");
        ServiceRegistry.Clear<Clock>();
    }

    private static async Task VerifyBankAsync()
    {
        var bank = Bank.Shared();
        var settled = await bank.SettleAsync(3);
        Expect.True(settled == new Amount(300, "BRL"), "An async C++ result reaches C# through a Task");
        var stamped = await bank.DepositAsync(PolyGlueData.Copy([7]));
        Expect.True(stamped.ToArray().SequenceEqual((byte[])[7, 0xAA]), "Shared bytes reach an async C++ operation and come back through a Task");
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
        Expect.True(await Bank.AuditAsync(250) == "audited 250", "C# awaits a static async C++ operation");
        var refused = await Expect.ThrowsAsync<PolyGlueException>(() => Bank.AuditAsync(-1));
        Expect.True(refused.Status == PolyGlueStatus.InvalidArgument && refused.Message.EndsWith("cents must not be negative", StringComparison.Ordinal), "A failed static async operation keeps its status and message");
    }

    private static void VerifyConstants()
    {
        Expect.True(LedgerConstants.MaxEntries == 100 && LedgerConstants.Greeting == "Olá" && LedgerConstants.Lowest == long.MinValue && LedgerConstants.Half == 0.5f, "Constants keep their exact values");
        Expect.True(LedgerConstants.Currencies.SequenceEqual(["BRL", "EUR"]) && LedgerConstants.Seed.SequenceEqual((byte[])[80, 71, 255]) && LedgerConstants.Weights.SequenceEqual((byte[])[1, 255]), "List, bytes and array constants keep their items");
        Expect.True(LedgerConstants.DefaultKind == Kind.Expense && LedgerConstants.NoLimit is null, "Enum and optional constants keep their values");

        var receipt = new Receipt("ana");
        Expect.True(receipt.Cents == 100 && receipt.Currency == "BRL" && receipt.Kind == Kind.Expense && receipt.Tags.SequenceEqual(["paid"]) && receipt.Rate == 0.25f && receipt.Note is null, "A record takes the defaults the IDL declares");
        Expect.True(Ledger.Stamp(receipt) == "ana 100 BRL 1 paid 0.250000 none", "The defaults reach C++ exactly");
    }
}
