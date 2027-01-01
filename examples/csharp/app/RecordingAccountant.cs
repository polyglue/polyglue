using System.Collections.Generic;
using Books;

namespace LedgerChecks;

// A C# accountant that records the entries C++ hands it.
public sealed class RecordingAccountant : Accountant
{
    public List<string> Titles { get; } = new();

    public void OnEntry(Entry entry)
    {
        Titles.Add(entry.Title);
    }
}
