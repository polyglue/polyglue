using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using Conformance.Hosts;
using Conformance.Pairs;
using Conformance.Rails;
using Conformance.Roads;
using Conformance.Units;

namespace Conformance.CSharp;

// The partner that C# implements for external types and the types of other modules.
internal sealed class CSharpTravelPartner : TravelPartner
{
    private Mark? kept;

    public Mark NextMark(Mark mark) => kept = Follow(mark);

    public Mark KeptMark() => kept ?? throw new InvalidOperationException("The C# partner keeps no mark");

    public async Task<Mark> LaterMarkAsync(Mark mark, CancellationToken cancellationToken)
    {
        await Task.Delay(1, CancellationToken.None);
        return Follow(mark);
    }

    public Mark WrongMark() => new("wrong", -1);

    public Distance Twice(Distance length) => new(length.Meters * 2);

    public IReadOnlyList<Distance?> TwiceAll(IReadOnlyList<Span> spans, Distance? extra) => [.. spans.Select(span => Twice(span.Length)), extra is null ? null : Twice(extra)];

    public Road Widen(Road way) => new(way.Name + "+", new Span(way.Span.Start, Twice(way.Span.Length)));

    public async Task<Gauge> WrongGaugeAsync(Gauge gauge, CancellationToken cancellationToken)
    {
        await Task.Delay(1, CancellationToken.None);
        return new Gauge(new Width(new Distance(-1)));
    }

    public Span Combine(Road way, Rail rail) => new(way.Span.Start, new Distance(way.Span.Length.Meters + rail.Span.Length.Meters));

    public Journey Plan(Road way, Rail rail) => new(way, rail, new Distance(Combine(way, rail).Length.Meters + rail.Gauge.Meters));

    private static Mark Follow(Mark mark) => new(mark.Label + "+", mark.Weight * 2);
}
