using Books;

namespace LedgerChecks;

// A teller that staffs a counter, so the variant checks never create the app's teller service.
public sealed class CounterTeller : Teller
{
    public string Greet(string name)
    {
        return $"Olá, {name}";
    }
}
