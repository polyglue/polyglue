using System;

namespace Conformance.Hosts;

// Converts between the distance of the app and its meters for C#, and rejects a negative distance in both directions.
public static class DistanceAdapter
{
    public static double ToRepresentation(Distance value) => Validated(value.Meters);

    public static Distance FromRepresentation(double value) => new(Validated(value));

    private static double Validated(double meters) => meters >= 0 ? meters : throw new ArgumentException("The distance is negative");
}
