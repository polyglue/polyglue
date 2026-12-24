using System.Collections.Generic;
using System.Threading;
using System.Threading.Tasks;
using App.Maps;
using Geo;

namespace GeoChecks;

// Picks the last marker of the board and makes markers that count their own taps.
public sealed class LastMarkerPicker : MarkerPicker
{
    public Marker Pick(IReadOnlyList<Marker> markers) => markers[^1];

    public Task<Marker> CreateAsync(string title, CancellationToken cancellationToken)
    {
        var taps = 0;
        return Task.FromResult(new Marker(title, () => ++taps));
    }
}
