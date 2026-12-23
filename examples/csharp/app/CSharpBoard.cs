using System.Collections.Generic;
using System.Linq;
using System.Threading.Tasks;
using Books;
using Forex;
using PolyGlue;

namespace LedgerChecks;

// A board that C# implements. Every operation but the last one comes from the rates module, with its containers and its stream.
public sealed class CSharpBoard(IReadOnlyList<Rate> rates) : CityBoard
{
    public IReadOnlyList<Rate> Stock(Rate? first)
    {
        return first is null ? rates : [first];
    }

    public PolyGlueResult<IReadOnlyList<Rate>, string> Named(IReadOnlyDictionary<string, Rate> named)
    {
        return named.Count == 0 ? PolyGlueResult<IReadOnlyList<Rate>, string>.Failure("empty") : PolyGlueResult<IReadOnlyList<Rate>, string>.Success([.. named.Values]);
    }

    public async IAsyncEnumerable<Rate> Updates()
    {
        foreach (var rate in rates)
        {
            await Task.Yield();
            yield return rate;
        }
    }

    public string City()
    {
        return "Curitiba";
    }
}
