#nullable enable

using System;

namespace PolyGlue;

// An exact UTC instant, counted in microseconds since 1970-01-01T00:00:00Z without leap seconds. Its range is wider than the years 1 to 9999 of DateTimeOffset, so it converts to one only when the instant fits.
public readonly record struct PolyGlueTimestamp(long Microseconds) : IComparable<PolyGlueTimestamp>
{
    // The current instant in whole microseconds. The clock counts finer ticks, which this instant leaves out.
    public static PolyGlueTimestamp Now()
    {
        return new PolyGlueTimestamp((DateTimeOffset.UtcNow.UtcTicks - DateTimeOffset.UnixEpoch.UtcTicks) / TimeSpan.TicksPerMicrosecond);
    }

    // A DateTimeOffset counts 100-nanosecond ticks, so one that is not a whole number of microseconds is rejected instead of rounded.
    public static PolyGlueTimestamp FromDateTimeOffset(DateTimeOffset value)
    {
        var ticks = value.UtcTicks - DateTimeOffset.UnixEpoch.UtcTicks;

        if (ticks % TimeSpan.TicksPerMicrosecond != 0)
        {
            throw new ArgumentException("The instant is not a whole number of microseconds", nameof(value));
        }

        return new PolyGlueTimestamp(ticks / TimeSpan.TicksPerMicrosecond);
    }

    // The DateTimeOffset in UTC, which throws ArgumentOutOfRangeException when the instant is outside the years 1 to 9999.
    public DateTimeOffset ToDateTimeOffset()
    {
        if (Microseconds > (DateTimeOffset.MaxValue.UtcTicks - DateTimeOffset.UnixEpoch.UtcTicks) / TimeSpan.TicksPerMicrosecond || Microseconds < (DateTimeOffset.MinValue.UtcTicks - DateTimeOffset.UnixEpoch.UtcTicks) / TimeSpan.TicksPerMicrosecond)
        {
            throw new ArgumentOutOfRangeException(nameof(Microseconds), "The instant is outside the years 1 to 9999");
        }

        return DateTimeOffset.UnixEpoch.AddTicks(Microseconds * TimeSpan.TicksPerMicrosecond);
    }

    public int CompareTo(PolyGlueTimestamp other)
    {
        return Microseconds.CompareTo(other.Microseconds);
    }
}
