using Books;

namespace LedgerChecks;

// A plain account C# implements, which C++ cannot cast to savings.
public sealed class PettyAccount : Account
{
    public string Name()
    {
        return "petty";
    }
}
