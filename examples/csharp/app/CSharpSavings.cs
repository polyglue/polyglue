using Books;

namespace LedgerChecks;

// A savings account C# implements, which triples what it earns. C# binds it as savings even where C++ expects an account.
public sealed class CSharpSavings : Savings
{
    public string Name()
    {
        return "csharp savings";
    }

    public string Name(bool formal)
    {
        return formal ? "csharp savings account" : Name();
    }

    public long Earn(long cents)
    {
        return cents * 3;
    }
}
