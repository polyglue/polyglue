using Geo;

namespace App.Maps;

// Lets other languages reach a marker of the app.
public sealed class AppMarkerHandle(Marker marker) : MarkerHandle
{
    public string Title() => marker.Title;

    public int Tap() => marker.Tap();
}
