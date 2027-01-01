using System;
using System.Collections.Generic;
using System.Threading;
using System.Threading.Tasks;
using Subscriptions;

namespace LedgerChecks;

// Answers only after a pause, or refuses, and notes whether a level arrived while it was still busy with another.
public sealed class SlowListener(bool refuses = false) : LevelListener
{
    private int busy;

    public List<int> Levels { get; } = [];

    public bool Overlapped { get; private set; }

    public async Task ReceiveAsync(int level, CancellationToken cancellationToken = default)
    {
        Overlapped |= Interlocked.Exchange(ref busy, 1) == 1;
        await Task.Delay(2, cancellationToken);
        Levels.Add(level);
        Interlocked.Exchange(ref busy, 0);

        if (refuses)
        {
            throw new InvalidOperationException("The listener is full");
        }
    }
}
