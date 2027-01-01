using System;
using Conformance.Pairs;

namespace Conformance.Hosts;

// Converts between the mark of the app and its representation for C#, and rejects a negative weight in both directions.
public static class MarkAdapter
{
    public static MarkValue ToRepresentation(Mark value) => new(value.Label, Validated(value.Weight));

    public static Mark FromRepresentation(MarkValue value) => new(value.Label, Validated(value.Weight));

    private static double Validated(double weight) => weight >= 0 ? weight : throw new ArgumentException("The weight is negative");
}
