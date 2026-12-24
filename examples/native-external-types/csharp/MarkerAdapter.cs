using System;
using Geo;

namespace App.Maps;

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
public static class MarkerAdapter
{
    public static MarkerHandle ToRepresentation(Marker value)
    {
        Validated(value.Title);
        return new AppMarkerHandle(value);
    }

    public static Marker FromRepresentation(MarkerHandle value) => new(Validated(value.Title()), value.Tap);

    private static string Validated(string title)
    {
        if (title.Length == 0)
        {
            throw new ArgumentException("The marker has no title");
        }

        return title;
    }
}
