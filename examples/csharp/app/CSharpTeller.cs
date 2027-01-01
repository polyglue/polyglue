using Books;

namespace LedgerChecks;

// The app's teller. The IDL names it, so the generated code creates it the first time any language uses the teller service.
public sealed class CSharpTeller : Teller
{
    public static int Created { get; private set; }

    public CSharpTeller()
    {
        Created++;
    }

    public string Greet(string name)
    {
        return $"Olá, {name}";
    }
}
