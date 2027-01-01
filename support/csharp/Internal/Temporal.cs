#nullable enable

using System;

namespace PolyGlue.Internal;

// The dates and times of .NET as the numbers of polyglue/time.h. A value that .NET cannot hold fails with InvalidDescriptor.
internal static class Temporal
{
    private const long EpochDay = 719_162;
    private const long EpochMicroseconds = EpochDay * TimeSpan.MicrosecondsPerDay;

    internal static long Date(DateOnly value) => value.DayNumber - EpochDay;
    internal static long Time(TimeOnly value) => value.Ticks / TimeSpan.TicksPerMicrosecond;

    // Ticks count from the year 1, so the part below a microsecond is dropped toward the past.
    internal static long Timestamp(DateTimeOffset value) => value.UtcTicks / TimeSpan.TicksPerMicrosecond - EpochMicroseconds;

    // A TimeSpan reaches further than the nanoseconds of a duration, which end after about 292 years.
    internal static long Duration(TimeSpan value)
    {
        try
        {
            return checked(value.Ticks * TimeSpan.NanosecondsPerTick);
        }
        catch (OverflowException)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidArgument, "The duration is outside the range of 64-bit nanoseconds");
        }
    }

    internal static DateOnly Date(long days)
    {
        return DateOnly.FromDayNumber((int)Ranged(days + EpochDay, DateOnly.MaxValue.DayNumber));
    }

    internal static TimeOnly Time(long microseconds)
    {
        return new TimeOnly(Ranged(microseconds, TimeOnly.MaxValue.Ticks / TimeSpan.TicksPerMicrosecond) * TimeSpan.TicksPerMicrosecond);
    }

    internal static DateTimeOffset Timestamp(long microseconds)
    {
        // The largest values wrap around to a negative number, which is out of range too.
        return new DateTimeOffset(Ranged(unchecked(microseconds + EpochMicroseconds), DateTimeOffset.MaxValue.Ticks / TimeSpan.TicksPerMicrosecond) * TimeSpan.TicksPerMicrosecond, TimeSpan.Zero);
    }

    // A TimeSpan counts ticks of 100 nanoseconds, and a part below one is floored.
    internal static TimeSpan Duration(long nanoseconds)
    {
        var (ticks, rest) = Math.DivRem(nanoseconds, TimeSpan.NanosecondsPerTick);
        return new TimeSpan(rest < 0 ? ticks - 1 : ticks);
    }

    private static long Ranged(long value, long maximum)
    {
        return value >= 0 && value <= maximum ? value : throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor);
    }
}
