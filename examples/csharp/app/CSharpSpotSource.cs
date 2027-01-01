using Books;
using Forex;

namespace LedgerChecks;

// A spot source that C# implements. It inherits the rates module's source, so it keeps its spread when it crosses as a source.
public sealed class CSharpSpotSource : SpotSource
{
    public Rate Current(string pair)
    {
        return new Rate(pair, 5300, Quote.Spot);
    }

    public int Spread()
    {
        return 3;
    }
}
