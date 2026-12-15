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
}
