using System;
using Conformance.Pairs;

namespace Conformance.CSharp;

// The dates, times, identifiers, enums and flags of C#.
internal static class CSharpStampCases
{
    internal static readonly (string Id, DateOnly Value)[] Dates = [("time-uuid.date.calendar", new DateOnly(2024, 2, 29)), ("time-uuid.date.timezone-independence", new DateOnly(9999, 12, 31))];
    internal static readonly (string Id, TimeOnly Value)[] Times = [("time-uuid.time.time-of-day", new TimeOnly(9, 30)), ("time-uuid.time.end-of-day", new TimeOnly(863_999_999_990))];
    internal static readonly (string Id, DateTimeOffset Value)[] Timestamps = [("time-uuid.timestamp.utc-instant", DateTimeOffset.FromUnixTimeSeconds(1_000_000_000)), ("time-uuid.timestamp.precision", DateTimeOffset.FromUnixTimeMilliseconds(-1))];
    internal static readonly (string Id, TimeSpan Value)[] Durations = [("time-uuid.duration.precision", TimeSpan.FromDays(2) + TimeSpan.FromMicroseconds(1)), ("time-uuid.duration.negative", TimeSpan.FromMicroseconds(-1_500_001))];
    internal static readonly (string Id, Guid Value)[] Uuids = [("", Guid.Parse("ffeeddcc-bbaa-4988-8766-554433221100")), ("time-uuid.uuid.canonical-bytes", Guid.Parse("00112233-4455-4677-8899-aabbccddeeff"))];
    internal static readonly (string Id, Level Value)[] Levels = [("", Level.Low), ("", Level.Middle), ("named-types.enum.members", Level.High)];
    internal static readonly (string Id, Access Value)[] Accesses = [("", 0), ("", Access.Back), ("named-types.flags.combined", Access.Front | Access.Roof)];
    internal static readonly (string Id, Badge Value)[] Badges = [("", new Badge(Level.Low, Access.Front | Access.Roof)), ("", new Badge(Level.High, 0))];

    internal const Level UnknownLevel = (Level)99;
    internal const Access UnknownAccess = (Access)4;

    // C# has no date after the year 9999, so building one throws.
    internal static DateOnly DistantDate() => DateOnly.MaxValue.AddDays(1);
}
