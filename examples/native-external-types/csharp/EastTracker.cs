using App.Maps;
using Geo;

namespace GeoChecks;

// Moves each point it receives east by the given degrees, so a large step leaves the map and its result fails to convert.
public sealed class EastTracker(double degrees) : Tracker
{
    public GeoPoint Report(GeoPoint point) => point with { Longitude = point.Longitude + degrees };
}
