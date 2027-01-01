using System;
using System.Linq;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// Calls every operation of a stamp partner from C# and records each passed case.
internal sealed class CSharpStampConsumer
{
    private readonly StampPartner partner;
    private readonly CSharpRecorder recorder;

    internal CSharpStampConsumer(StampPartner partner, string provider)
    {
        this.partner = partner;
        recorder = new CSharpRecorder(provider);
    }

    internal void Verify()
    {
        recorder.Run(CSharpStampCases.Dates, partner.NextDate, partner.EchoDate);
        recorder.Run(CSharpStampCases.Times, partner.NextTime, partner.EchoTime);
        recorder.Run(CSharpStampCases.Timestamps, partner.NextTimestamp, partner.EchoTimestamp);
        recorder.Run(CSharpStampCases.Durations, partner.NextDuration, partner.EchoDuration);
        recorder.Run(CSharpStampCases.Uuids, partner.NextUuid, partner.EchoUuid);
        recorder.Run(CSharpStampCases.Levels, partner.NextLevel, partner.EchoLevel);
        recorder.Run(CSharpStampCases.Accesses, partner.NextAccess, partner.EchoAccess);
        VerifyBadges();
        VerifyRejections();
    }

    // Enums and flags travel as record fields and inside list elements.
    private void VerifyBadges()
    {
        var low = CSharpStampCases.Badges[0].Value;
        var high = CSharpStampCases.Badges[1].Value;
        var same = partner.NextBadge(low) == high && partner.ReversedBadges([low, low, high]).SequenceEqual([high, low, low]);
        recorder.Require(same, "named-types.enum.members", "record-and-collection");
        recorder.Require(same, "named-types.flags.combined", "record-and-collection");
    }

    // C# cannot build a date outside its range, an unknown enum or flags value never reaches the provider, and a provider that returns one fails its call.
    private void VerifyRejections()
    {
        recorder.Require(RefusesDistantDate() && CSharpRecorder.Failure(() => partner.DistantDate()) != PolyGlueStatus.Ok, "time-uuid.date.out-of-range", "invalid-values");
        var sentLevel = CSharpRecorder.Failure(() => partner.EchoLevel(CSharpStampCases.UnknownLevel));
        recorder.Require(sentLevel == PolyGlueStatus.InvalidArgument && CSharpRecorder.Failure(() => partner.UnknownLevel()) != PolyGlueStatus.Ok, "named-types.enum.unknown-value", "invalid-values");
        var sentAccess = CSharpRecorder.Failure(() => partner.EchoAccess(CSharpStampCases.UnknownAccess));
        recorder.Require(sentAccess == PolyGlueStatus.InvalidArgument && CSharpRecorder.Failure(() => partner.UnknownAccess()) != PolyGlueStatus.Ok, "named-types.flags.unknown-bits", "invalid-values");
    }

    private static bool RefusesDistantDate()
    {
        try
        {
            CSharpStampCases.DistantDate();
        }
        catch (ArgumentOutOfRangeException)
        {
            return true;
        }

        return false;
    }
}
