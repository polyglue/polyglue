using System.Collections.Generic;
using System.Linq;
using Books;
using PolyGlue;

namespace LedgerChecks;

// A C# auditor that adds one item to every collection of the budget C++ hands it.
public sealed class CountingAuditor : Auditor
{
    public Budget Recount(Budget budget)
    {
        var limits = new Dictionary<string, int>(budget.Limits) { ["csharp"] = 2 };
        var tags = new HashSet<string>(budget.Tags) { "csharp" };
        return new Budget([.. budget.Daily, 5], [.. budget.Paid, false], [.. budget.Rates, 1.5F], [.. budget.Kinds, Kind.Income], [.. budget.Payees, "csharp"], [.. budget.Receipts, new byte[] { 9 }], [.. budget.Amounts, new Amount(2, "EUR")], budget.Adjustments, tags, limits, [.. budget.Groups, new[] { "csharp" }]);
    }

    // A positive amount is approved, and anything else is refused as a business result.
    public PolyGlueResult<string, Refusal> Approve(long cents)
    {
        return cents > 0 ? PolyGlueResult<string, Refusal>.Success($"approved {cents}") : PolyGlueResult<string, Refusal>.Failure(Refusal.Overdrawn);
    }

    // The retained progress C++ handed over, and a scoped one kept past its call.
    public static Progress? Followed { get; private set; }

    public static Progress? Peeked { get; private set; }

    public string Frame(string title, Caption caption)
    {
        return caption(title);
    }

    public void Follow(Progress progress)
    {
        Followed = progress;
    }

    public void Peek(Progress progress)
    {
        Peeked = progress;
    }

    // The receipt C++ lent for one call, kept past that call, and the shared receipt it archived.
    public static PolyGlueData? Weighed { get; private set; }

    private PolyGlueData? storedArchived;

    public uint Weigh(PolyGlueData receipt)
    {
        Weighed = receipt;
        return (uint)receipt.ToArray().Sum(item => item);
    }

    public void Mark(PolyGlueData receipt)
    {
        receipt.Write([7]);
    }

    public void Archive(PolyGlueData receipt)
    {
        storedArchived = receipt;
    }

    public PolyGlueData Archived()
    {
        return storedArchived ?? PolyGlueData.Allocate(0);
    }

    // Keeps the accounts C++ lends, which it retained, and adds one of its own that C++ receives.
    public IReadOnlyList<Account> Team(IReadOnlyList<Account> accounts)
    {
        return [.. accounts, new PettyAccount()];
    }

    // Keeps the branch's vault and drawer, which it retained, and adds a loan of its own that C++ receives.
    public Branch Inspect(Branch branch)
    {
        return new Branch(branch.Title + " inspected", branch.Vault, new CSharpSavings(), branch.Drawer);
    }
}
