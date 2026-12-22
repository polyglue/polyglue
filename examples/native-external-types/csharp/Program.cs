using System;
using System.Threading.Tasks;
using App.Maps;
using Geo;
using PolyGlue;

namespace GeoChecks;

// C# calls the C++ location service with the app's own GeoPoint, which each side converts through its adapter, and lets C++ call a C# tracker the same way.
internal static class Program
{
    private static async Task Main()
    {
        var service = LocationService.Create();
        Expect(service.Current(), new GeoPoint(-23.5, -46.6), "the current point is the app's GeoPoint");
        Expect(service.Move(service.Current(), 111000), new GeoPoint(-22.5, -46.6), "a point moved one degree north");
        Expect(await service.LastAsync(), new GeoPoint(-22.5, -46.6), "the last point from an async call");

        var office = service.Stop("Office");
        Expect(office, new Stop("Office", new GeoPoint(-22.5, -46.6)), "a stop holding the current point");
        Expect<Found>(service.Visit(new Stop("Beach", new GeoPoint(-10, 1))), new Found.Place(new GeoPoint(-10, 1)), "a stop in the south is a place");
        Expect<Found>(service.Visit(new Stop("Harbor", new GeoPoint(10, 1))), new Found.Nothing(), "a stop in the north finds nothing");
        Expect(service.Nearest([new GeoPoint(12, 1), new GeoPoint(-12, 2)]), new GeoPoint(-12, 2), "the first southern point of a list");
        Expect(service.Nearest([new GeoPoint(12, 1)]), null, "no southern point");

        // C++ calls the C# tracker, which receives and returns the app's GeoPoint.
        Expect(service.Follow(new EastTracker(1.5), new GeoPoint(-5, 10)), new GeoPoint(-5, 11.5), "a point the C# tracker moved east");

        // The adapter rejects an argument outside the map before the call, the C++ adapter rejects a result outside the map, and a tracker that leaves the map fails the call.
        ExpectConversionFailure(() => service.Move(new GeoPoint(-95, 0), 1), "an argument outside the map");
        ExpectConversionFailure(() => service.Move(null!, 1), "a missing argument");
        ExpectConversionFailure(() => service.Move(new GeoPoint(89.5, 0), 222000), "a result outside the map");
        ExpectConversionFailure(() => service.Follow(new EastTracker(200), new GeoPoint(0, 0)), "a tracker result outside the map");
        ExpectConversionFailure(() => service.Nearest([new GeoPoint(-12, 2), new GeoPoint(0, 190)]), "a list element outside the map");

        // A Distance crosses as a plain float64, directly, in a record, as an optional value and through an odometer that C++ calls.
        var leg = service.Leg(new Distance(1000), new Distance(250));
        Expect(leg, new Leg(new Distance(1000), new Distance(250)), "a leg holding two distances");
        Expect(service.Leg(new Distance(1000), null).Detour, null, "a leg with no detour");
        Expect(service.Remaining(leg, new Distance(400)), new Distance(850), "the distance left");
        Expect(service.Measure(new TripOdometer(100), new Distance(50)), new Distance(150), "a distance the C# odometer added");
        Expect(service.Walked(), new Distance(150), "the distance walked");
        ExpectConversionFailure(() => service.Remaining(leg, new Distance(-1)), "a negative argument");
        ExpectConversionFailure(() => service.Remaining(leg, new Distance(2000)), "a negative result");
        ExpectConversionFailure(() => service.Measure(new TripOdometer(-100), new Distance(50)), "a negative odometer result");
        Console.WriteLine("C# external types passed");
    }

    private static void Expect<T>(T actual, T expected, string what)
    {
        if (!Equals(actual, expected))
        {
            throw new InvalidOperationException($"The check failed: {what}: received {actual}, expected {expected}");
        }
    }

    private static void ExpectConversionFailure(Action action, string what)
    {
        try
        {
            action();
        }
        catch (PolyGlueException error)
        {
            Expect(error.Status, PolyGlueStatus.ConversionFailed, what);
            return;
        }

        throw new InvalidOperationException($"The check failed: {what}");
    }
}
