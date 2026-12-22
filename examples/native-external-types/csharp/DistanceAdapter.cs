using System;

namespace App.Maps;

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
public static class DistanceAdapter
{
    public static double ToRepresentation(Distance value) => Validated(value.Meters);

    public static Distance FromRepresentation(double value) => new(Validated(value));

    private static double Validated(double meters)
    {
        if (!double.IsFinite(meters) || meters < 0)
        {
            throw new ArgumentException("The distance is negative");
        }

        return meters;
    }
}
