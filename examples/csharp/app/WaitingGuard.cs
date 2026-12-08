using System;
using System.Threading;
using Books;

namespace LedgerChecks;

// Waits until its caller cancels the token, which a cancelled token ends at once.
public sealed class WaitingGuard : Guard
{
    public bool Watch(CancellationToken token)
    {
        return token.WaitHandle.WaitOne(TimeSpan.FromSeconds(10));
    }
}
