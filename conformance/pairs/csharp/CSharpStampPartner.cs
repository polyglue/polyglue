using System;
using System.Collections.Generic;
using System.Linq;
using Conformance.Pairs;

namespace Conformance.CSharp;

// The partner that C# implements for dates, times, identifiers, enums and flags.
internal sealed class CSharpStampPartner : StampPartner
{
    public DateOnly NextDate(DateOnly value) => CSharpCases.Follow(CSharpStampCases.Dates, value);
    public TimeOnly NextTime(TimeOnly value) => CSharpCases.Follow(CSharpStampCases.Times, value);

    public DateTimeOffset NextTimestamp(DateTimeOffset value) => CSharpCases.Follow(CSharpStampCases.Timestamps, value);

    public TimeSpan NextDuration(TimeSpan value) => CSharpCases.Follow(CSharpStampCases.Durations, value);

    public Guid NextUuid(Guid value) => CSharpCases.Follow(CSharpStampCases.Uuids, value);

    public Level NextLevel(Level value) => CSharpCases.Follow(CSharpStampCases.Levels, value);

    public Access NextAccess(Access value) => CSharpCases.Follow(CSharpStampCases.Accesses, value);

    public Badge NextBadge(Badge value) => CSharpCases.Follow(CSharpStampCases.Badges, value);

    public IReadOnlyList<Badge> ReversedBadges(IReadOnlyList<Badge> value) => value.Reverse().ToArray();

    public DateOnly EchoDate(DateOnly value) => value;
    public TimeOnly EchoTime(TimeOnly value) => value;

    public DateTimeOffset EchoTimestamp(DateTimeOffset value) => value;

    public TimeSpan EchoDuration(TimeSpan value) => value;

    public Guid EchoUuid(Guid value) => value;

    public Level EchoLevel(Level value) => value;

    public Access EchoAccess(Access value) => value;

    public DateOnly DistantDate() => CSharpStampCases.DistantDate();

    public Level UnknownLevel() => CSharpStampCases.UnknownLevel;

    public Access UnknownAccess() => CSharpStampCases.UnknownAccess;
}
