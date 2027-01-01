using Books;

namespace LedgerChecks;

// A C# stamp with a fixed mark, which a C# callback returns to C++.
public sealed class CSharpStamp(string mark) : Stamp
{
    public string Mark()
    {
        return mark;
    }
}
