using Forex;

namespace LedgerChecks;

// A source of rates that C# implements for an interface of the rates module.
public sealed class CSharpRateSource : RateSource
{
    public Rate Current(string pair)
    {
        return new Rate(pair, 5400, Quote.Forward);
    }
}
