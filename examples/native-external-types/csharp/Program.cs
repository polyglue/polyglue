using System;
using System.Collections.Generic;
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
        await CheckRoutes(new GeoPoint(-23.5, -46.5), new GeoPoint(-22.5, -46.5));
        await CheckMarkers(new GeoPoint(-23.5, -46.5));
        Console.WriteLine("C# external types passed");
    }

    // The app's types cross in lists, in a generic record, through a callback and in a stream.
    private static async Task CheckRoutes(GeoPoint home, GeoPoint office)
    {
        var guide = RouteGuide.Create();
        var ends = guide.Ends([home, new GeoPoint(-23, -46.5), office]);
        Expect(ends, new SpanGeoPoint(home, office), "the ends of a route");
        Expect(guide.Reversed(ends), new SpanGeoPoint(office, home), "the ends the other way round");
        Expect(string.Join(", ", guide.Legs(new Distance(900), 200)), string.Join(", ", new Distance(700), new Distance(200)), "a distance split into legs");
        Expect(guide.Total([new Distance(300), new Distance(150)]), new Distance(450), "the total of a list of distances");
        Expect(guide.Walk(home, (point, walked) => new GeoPoint(point.Latitude, point.Longitude + walked.Meters / 100)), new GeoPoint(-23.5, -43.5), "a walk the C# callback moved east");
        ExpectConversionFailure(() => guide.Reversed(new SpanGeoPoint(home, new GeoPoint(-95, 0))), "a generic record that leaves the map");
        ExpectConversionFailure(() => guide.Legs(new Distance(900), 1000), "a list result with a negative distance");
        ExpectConversionFailure(() => guide.Total([new Distance(300), new Distance(-1)]), "a negative distance in a list");
        ExpectConversionFailure(() => guide.Walk(home, (point, walked) => new GeoPoint(point.Latitude, 200)), "a callback result outside the map");

        var latitudes = new List<double>();

        await foreach (var point in guide.Trail(home, 20))
        {
            latitudes.Add(point.Latitude);
        }

        Expect(latitudes.Count, 20, "the points of a stream");
        Expect(latitudes[19], -3.5, "the last point of a stream");
        Expect(await EndOfTrail(guide), PolyGlueStatus.ConversionFailed, "a stream that leaves the map");
    }

    // A marker stays the same live object of its owner, so a tap from any side reaches the code of the side that made it.
    private static async Task CheckMarkers(GeoPoint home)
    {
        var board = MarkerBoard.Create();
        var taps = 0;
        var flag = new Marker("Flag", () => ++taps);
        var placed = board.Place(flag);
        Expect((placed.Title, placed.Tap(), taps), ("Flag", 1, 1), "a tap through C++ reaches the C# marker");

        var tower = board.Place(board.Landmark("Tower"));
        Expect(tower.Tap(), 1, "a tap of a C++ marker");
        Expect(board.TapAll([flag, tower]), 4, "a list of markers of both sides");
        Expect(board.Find("Tower")?.Tap(), 3, "a found marker");
        Expect(board.Find("Bridge"), null, "no such marker");

        var pin = board.Pin(flag, home);
        Expect((pin.Marker.Title, pin.Point), ("Flag", home), "a pinned marker");
        Expect(board.Unpin(pin).Tap(), 3, "a marker taken from its pin");
        Expect((await board.LastAsync()).Title, "Tower", "the last marker from an async call");

        var titles = new List<string>();

        await foreach (var marker in board.Tour())
        {
            titles.Add(marker.Title);
        }

        Expect(string.Join(", ", titles), "Flag, Tower", "the markers of a stream");
        Expect(board.PickWith(new LastMarkerPicker()).Tap(), 4, "the marker the C# picker chose");
        var dressed = board.Dress(marker => new Marker($"Big {marker.Title}", marker.Tap));
        Expect((dressed.Title, dressed.Tap()), ("Big Tower", 5), "the marker a C# callback dressed");
        Expect((await board.OrderAsync(new LastMarkerPicker(), "Bridge")).Tap(), 1, "a marker the C# picker made");

        ExpectConversionFailure(() => board.Place(new Marker("", () => 0)), "an argument without a title");
        ExpectConversionFailure(() => board.Landmark(""), "a result without a title");
        ExpectConversionFailure(() => board.TapAll([flag, new Marker("", () => 0)]), "a list element without a title");
        Expect(await EndOfOrder(board), PolyGlueStatus.ConversionFailed, "a picker result without a title");
        board.Clear();
        Expect(taps, 3, "a refused call taps nothing");
    }

    private static async Task<PolyGlueStatus> EndOfTrail(RouteGuide guide)
    {
        try
        {
            await foreach (var point in guide.Trail(new GeoPoint(88, 0), 5))
            {
                Expect(point.Latitude <= 90, true, "a point on the map");
            }
        }
        catch (PolyGlueException error)
        {
            return error.Status;
        }

        return PolyGlueStatus.Ok;
    }

    private static async Task<PolyGlueStatus> EndOfOrder(MarkerBoard board)
    {
        try
        {
            _ = await board.OrderAsync(new LastMarkerPicker(), "");
        }
        catch (PolyGlueException error)
        {
            return error.Status;
        }

        return PolyGlueStatus.Ok;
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
