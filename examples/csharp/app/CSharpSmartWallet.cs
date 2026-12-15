using System.Threading;
using System.Threading.Tasks;
using Books;

namespace LedgerChecks;

// A smart wallet C# implements. Passed or stored as a wallet, it still binds as a smart wallet, so C++ casts it down.
public sealed class CSharpSmartWallet : SmartWallet
{
    public async Task<long> PayAsync(long cents, CancellationToken cancellationToken)
    {
        await Task.Yield();
        return cents - 10;
    }

    public Task<string> ReceiptAsync(CancellationToken cancellationToken)
    {
        return Task.FromResult("sent");
    }

    public int Cards()
    {
        return 2;
    }
}
