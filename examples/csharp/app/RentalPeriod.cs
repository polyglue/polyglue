namespace LedgerChecks;

// How many days a rental lasts, which the app already uses and PolyGlue never generates.
public sealed record RentalPeriod(int Days);
