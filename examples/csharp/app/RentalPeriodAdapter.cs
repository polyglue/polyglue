using System;

namespace LedgerChecks;

// Converts between the app's RentalPeriod and the days that cross languages, and refuses a negative period that C++ sends.
public static class RentalPeriodAdapter
{
    public static int ToRepresentation(RentalPeriod value) => value.Days;

    public static RentalPeriod FromRepresentation(int days)
    {
        return days < 0 ? throw new ArgumentException("The rental ended before it started") : new RentalPeriod(days);
    }
}
