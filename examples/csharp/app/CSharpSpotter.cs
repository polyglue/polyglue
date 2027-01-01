using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using Books;
using PolyGlue;

namespace LedgerChecks;

// A C# spotter. It keeps the weak scanner C++ passed to Notice, which never keeps the scanner alive, and picks and redirects sightings.
public sealed class CSharpSpotter : Spotter
{
    // The weak scanner C++ passed to Notice, which the spotter keeps after the call.
    public PolyGlueWeakRef<Scanner>? Noticed { get; private set; }

    public PolyGlueWeakRef<Scanner> Notice(PolyGlueWeakRef<Scanner> scanner)
    {
        Noticed = scanner;
        return scanner;
    }

    public PolyGlueWeakRef<Scanner> PickSighted(Sighting sighting)
    {
        return sighting.Backup ?? sighting.Target;
    }

    public Sighting Redirect(PolyGlueWeakRef<Scanner> scanner, Sighting sighting)
    {
        return new Sighting(sighting.Name + " redirected", scanner, sighting.Target);
    }

    public IReadOnlyList<PolyGlueWeakRef<Scanner>> Line(IReadOnlyList<PolyGlueWeakRef<Scanner>> scanners)
    {
        return scanners.Reverse().ToList();
    }

    public IReadOnlyDictionary<string, PolyGlueWeakRef<Scanner>> Rooms(IReadOnlyDictionary<string, PolyGlueWeakRef<Scanner>> rooms)
    {
        return rooms.Where(room => "aeiou".Contains(room.Key[0])).ToDictionary(room => room.Key, room => room.Value);
    }

    public PolyGlueResult<PolyGlueWeakRef<Scanner>, string> First(IReadOnlyList<PolyGlueWeakRef<Scanner>> scanners)
    {
        return scanners.Count > 0 ? PolyGlueResult<PolyGlueWeakRef<Scanner>, string>.Success(scanners[0]) : PolyGlueResult<PolyGlueWeakRef<Scanner>, string>.Failure("nobody");
    }

    public Crowd Regroup(Crowd crowd)
    {
        return new Crowd(Line(crowd.Members), crowd.Rooms, crowd.Lead);
    }

    public async IAsyncEnumerable<PolyGlueWeakRef<Scanner>> Members(Crowd crowd)
    {
        foreach (var member in crowd.Members)
        {
            await Task.Yield();
            yield return member;
        }
    }

    public async IAsyncEnumerable<Crowd> Crowds(Crowd crowd)
    {
        await Task.Yield();
        yield return new Crowd(Line(crowd.Members), crowd.Rooms, crowd.Lead);
    }

    public async Task<Crowd> RegroupLaterAsync(PolyGlueWeakRef<Scanner> lead, Crowd crowd, CancellationToken cancellationToken)
    {
        await Task.Yield();
        return new Crowd(Line(crowd.Members), crowd.Rooms, PolyGlueResult<PolyGlueWeakRef<Scanner>, string>.Success(lead));
    }
}
