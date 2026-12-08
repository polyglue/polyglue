#nullable enable

using System;

namespace PolyGlue;

// A signed elapsed time in exact nanoseconds. A TimeSpan counts 100-nanosecond ticks, so the duration converts to one only when no nanoseconds would be lost.
public readonly record struct PolyGlueDuration(long Nanoseconds) : IComparable<PolyGlueDuration>
{
    // A TimeSpan longer than the signed 64-bit nanosecond range throws OverflowException.
    public static PolyGlueDuration FromTimeSpan(TimeSpan value)
    {
        return new PolyGlueDuration(checked(value.Ticks * TimeSpan.NanosecondsPerTick));
    }

    // The TimeSpan of this length, which throws InvalidOperationException when it is not a whole number of ticks, because a TimeSpan would round it.
    public TimeSpan ToTimeSpan()
    {
        if (Nanoseconds % TimeSpan.NanosecondsPerTick != 0)
        {
            throw new InvalidOperationException($"{Nanoseconds} nanoseconds is not a whole number of 100-nanosecond ticks");
        }

        return TimeSpan.FromTicks(Nanoseconds / TimeSpan.NanosecondsPerTick);
    }

    public int CompareTo(PolyGlueDuration other)
    {
        return Nanoseconds.CompareTo(other.Nanoseconds);
    }
}
