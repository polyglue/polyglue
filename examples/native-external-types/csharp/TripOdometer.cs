using App.Maps;
using Geo;

namespace GeoChecks;

// Adds each distance to the meters walked before, so a negative start makes a result that fails to convert.
public sealed class TripOdometer(double meters) : Odometer
{
    private double total = meters;

    public Distance Add(Distance walked)
    {
        total += walked.Meters;
        return new Distance(total);
    }
}
