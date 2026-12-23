using System;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// The dates, times, identifiers, enums and flags of C#.
internal static class CSharpStampCases
{
    internal static readonly (string Id, DateOnly Value)[] Dates = [("time-uuid.date.calendar", new DateOnly(2024, 2, 29)), ("time-uuid.date.timezone-independence", new DateOnly(9999, 12, 31))];
    internal static readonly (string Id, PolyGlueTimestamp Value)[] Timestamps = [("time-uuid.timestamp.utc-instant", new PolyGlueTimestamp(1_000_000_000_000_000)), ("time-uuid.timestamp.precision", new PolyGlueTimestamp(-1))];
    internal static readonly (string Id, PolyGlueDuration Value)[] Durations = [("time-uuid.duration.precision", new PolyGlueDuration(172_800_000_000_001)), ("time-uuid.duration.negative", new PolyGlueDuration(-1_500_000_001))];
    internal static readonly (string Id, Guid Value)[] Uuids = [("", Guid.Parse("ffeeddcc-bbaa-4988-8766-554433221100")), ("time-uuid.uuid.canonical-bytes", Guid.Parse("00112233-4455-4677-8899-aabbccddeeff"))];
    internal static readonly (string Id, Level Value)[] Levels = [("", Level.Low), ("", Level.Middle), ("named-types.enum.members", Level.High)];
    internal static readonly (string Id, Access Value)[] Accesses = [("", 0), ("", Access.Back), ("named-types.flags.combined", Access.Front | Access.Roof)];
    internal static readonly (string Id, Badge Value)[] Badges = [("", new Badge(Level.Low, Access.Front | Access.Roof)), ("", new Badge(Level.High, 0))];

    internal const Level UnknownLevel = (Level)99;
    internal const Access UnknownAccess = (Access)4;

    // C# has no date after the year 9999, so building one throws.
    internal static DateOnly DistantDate() => DateOnly.MaxValue.AddDays(1);
}
