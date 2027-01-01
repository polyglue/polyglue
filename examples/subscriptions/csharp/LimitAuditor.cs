using System.Threading;
using System.Threading.Tasks;
using Subscriptions;

namespace LedgerChecks;

// Finds a check right when it accepts the first level and refuses the second.
public sealed class LimitAuditor : LevelAuditor
{
    public async Task<bool> AuditAsync(LevelCheck check, CancellationToken cancellationToken = default)
    {
        return await check(1, cancellationToken) && !await check(2, cancellationToken);
    }
}
