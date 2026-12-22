using System;
using Geo;

namespace App.Maps;

// Converts between the app's GeoPoint and the GeoPointValue that crosses languages, and rejects a point outside the map in both directions.
public static class GeoPointAdapter
{
    public static GeoPointValue ToRepresentation(GeoPoint value)
    {
        RequireOnMap(value.Latitude, value.Longitude);
        return new GeoPointValue(value.Latitude, value.Longitude);
    }

    public static GeoPoint FromRepresentation(GeoPointValue value)
    {
        RequireOnMap(value.Latitude, value.Longitude);
        return new GeoPoint(value.Latitude, value.Longitude);
    }

    private static void RequireOnMap(double latitude, double longitude)
    {
        if (!(Math.Abs(latitude) <= 90 && Math.Abs(longitude) <= 180))
        {
            throw new ArgumentException("The point is outside the map");
        }
    }
}
