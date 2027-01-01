using System.Threading;
using System.Threading.Tasks;
using Books;

namespace LedgerChecks;

// A trust C# implements is an account, a synchronous interface, so it answers its name at once and pays out asynchronously.
public sealed class CSharpTrust : Trust
{
    public string Name()
    {
        return "trust";
    }

    public Task<long> PayoutAsync(CancellationToken cancellationToken)
    {
        return Task.FromResult(500L);
    }
}
