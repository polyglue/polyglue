using Books;

namespace LedgerChecks;

// A C# clock that C++ reads through its service slot.
public sealed class FixedClock : Clock
{
    private readonly long storedNow;

    public FixedClock(long now)
    {
        storedNow = now;
    }

    public long Now()
    {
        return storedNow;
    }
}
