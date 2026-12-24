using System;

namespace App.Maps;

// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
public sealed class Marker(string title, Func<int> onTap)
{
    public string Title { get; } = title;

    public int Tap() => onTap();
}
