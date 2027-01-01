using System;
using System.Threading.Tasks;
using Books;
using PolyGlue;

namespace LedgerChecks;

// Closing C# ends every reference C# still holds, so none of them reaches C++ again, and a later use attaches C# again.
public static class ClosedCallerChecks
{
    public static async Task Verify()
    {
        ServiceRegistry.Set<Account>(Ledger.Savings());
        var scanner = Scanner.Create();
        var bank = Bank.Create();
        var ticker = Ticker.Create();
        var service = ServiceRegistry.Get<Account>();
        var pace = Scheduler.Create().Pacer(2);
        var weak = new PolyGlueWeakRef<Scanner>(scanner);
        var unread = ticker.Payments(2);
        var reading = ticker.Payments(3).GetAsyncEnumerator();
        Expect.True(await reading.MoveNextAsync(), "A stream reads its first item");
        Expect.True(scanner.Blank(4).Size == 4 && service.Name().Length > 0 && pace(1, 3) && weak.Lock() is not null, "Every reference works while C# is attached");

        ServiceRegistry.Close(TimeSpan.FromSeconds(5));
        await Refused("A proxy reaches no C++ object", () => Task.FromResult(scanner.Blank(4)));
        await Refused("A service reaches no implementation", () => Task.FromResult(service.Name()));
        await Refused("A callback reaches no C++ closure", () => Task.FromResult(pace(1, 3)));
        await Refused("A weak reference locks nothing", () => Task.FromResult(weak.Lock()));
        await Refused("A proxy gives no weak reference", () => Task.FromResult(new PolyGlueWeakRef<Scanner>(scanner)));
        await Refused("An async call never starts", () => bank.SettleAsync(0));
        await Refused("An unread stream has no reader", () => unread.GetAsyncEnumerator().MoveNextAsync().AsTask());
        await Refused("An open stream asks for no item", () => reading.MoveNextAsync().AsTask());

        Expect.True(Scanner.Create().Blank(4).Size == 4 && ServiceRegistry.Get<Account>().Name().Length > 0, "A later use attaches C# again");
        await Refused("A later use never revives an earlier reference", () => Task.FromResult(scanner.Blank(4)));
        scanner.Dispose();
        weak.Dispose();
        ServiceRegistry.Clear<Account>();
        Console.WriteLine("References of a closed C# passed");
    }

    private static async Task Refused(string what, Func<Task> action)
    {
        var status = PolyGlueStatus.Ok;

        try
        {
            await action();
        }
        catch (PolyGlueException error)
        {
            status = error.Status;
        }

        Expect.True(status == PolyGlueStatus.ClosedAttachment, $"{what} after C# closed: {status}");
    }
}
