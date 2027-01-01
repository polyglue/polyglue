using System.Collections.Generic;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Threading;
using System.Threading.Tasks;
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

    // The new image Attach made, which C# keeps after handing C++ its own owner.
    public static PolyGlueData? Stamp { get; private set; }

    // Lists the attached image, the extra image and a new one, which C++ receives as shared bytes.
    public IReadOnlyList<PolyGlueData> Attach(Attachment attachment, PolyGlueData? extra)
    {
        Stamp = PolyGlueData.Copy([9]);

        // A list with a missing image fails to reach the caller after its first image was already prepared.
        if (attachment.Title == "torn")
        {
            return [Stamp, null!];
        }

        return extra is null ? [attachment.Image] : [attachment.Image, extra, Stamp];
    }

    // Wraps the last image in an attachment, or refuses an empty list as a business result.
    public PolyGlueResult<Attachment, Refusal> Choose(IReadOnlyList<PolyGlueData> images)
    {
        return images.Count == 0 ? PolyGlueResult<Attachment, Refusal>.Failure(Refusal.Overdrawn) : PolyGlueResult<Attachment, Refusal>.Success(new Attachment("chosen", images[^1]));
    }

    // The dusk image Shelve received, which C# keeps after the call.
    public static PolyGlueData? Shelved { get; private set; }

    // Keeps the dusk image and answers with the dawn image and a new noon image, which C++ receives as shared bytes.
    public IReadOnlyDictionary<string, PolyGlueData> Shelve(IReadOnlyDictionary<string, PolyGlueData> album)
    {
        Shelved = album["dusk"];
        return new Dictionary<string, PolyGlueData> { ["dawn"] = album["dawn"], ["noon"] = PolyGlueData.Copy([7]) };
    }

    // Keeps the accounts C++ lends, which it retained, and adds one of its own that C++ receives.
    public IReadOnlyList<Account> Team(IReadOnlyList<Account> accounts)
    {
        return [.. accounts, new PettyAccount()];
    }

    // Completes when a reader stops a tally early, which disposes its iterator.
    public static TaskCompletionSource TallyStopped { get; } = new(TaskCreationOptions.RunContinuationsAsynchronously);

    // Completes when the reader of an endless wait leaves, which cancels the token the iterator received.
    public static TaskCompletionSource WaitStopped { get; } = new(TaskCreationOptions.RunContinuationsAsynchronously);

    // Produces one amount and then waits for a second one that never comes, as a quiet price feed would.
    private static async IAsyncEnumerable<Amount> Waiting([EnumeratorCancellation] CancellationToken cancellationToken = default)
    {
        try
        {
            yield return new Amount(1, "EUR");
            await Task.Delay(Timeout.Infinite, cancellationToken);
        }
        finally
        {
            WaitStopped.TrySetResult();
        }
    }

    public IAsyncEnumerable<Amount> Tally(int count)
    {
        return count == int.MaxValue ? Waiting() : Counted(count);
    }

    // Produces one amount per step as a reader asks for them. A negative count fails after the first amount.
    private static async IAsyncEnumerable<Amount> Counted(int count)
    {
        var produced = 0;

        try
        {
            for (var step = 1; step <= System.Math.Max(count, 1); step++)
            {
                await Task.Yield();
                produced = step;
                yield return new Amount(step, "EUR");

                if (count < 0)
                {
                    throw new PolyGlueException(PolyGlueStatus.InvalidState, "The tally lost its books");
                }
            }
        }
        finally
        {
            if (produced < count)
            {
                TallyStopped.TrySetResult();
            }
        }
    }

    // Keeps the branch's vault and drawer, which it retained, and adds a loan of its own that C++ receives.
    public Branch Inspect(Branch branch)
    {
        return new Branch(branch.Title + " inspected", branch.Vault, new CSharpSavings(), branch.Drawer);
    }
}
