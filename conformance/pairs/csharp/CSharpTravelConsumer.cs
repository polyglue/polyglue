using System.Linq;
using System.Threading.Tasks;
using Conformance.Hosts;
using Conformance.Pairs;
using Conformance.Rails;
using Conformance.Roads;
using Conformance.Units;
using PolyGlue;

namespace Conformance.CSharp;

// Passes the classes of the app and the types of other modules to a partner from C# and records each passed case.
internal sealed class CSharpTravelConsumer
{
    private readonly TravelPartner partner;
    private readonly CSharpRecorder recorder;

    internal CSharpTravelConsumer(TravelPartner partner, string provider)
    {
        this.partner = partner;
        recorder = new CSharpRecorder(provider);
    }

    internal async Task VerifyAsync()
    {
        await VerifyTypesAsync();
        VerifyModules();
    }

    private async Task VerifyTypesAsync()
    {
        RequireType(partner.NextMark(new Mark("pin", 1.5)) == new Mark("pin+", 3), "descriptor-resolution");
        var spans = new[] { new Span("a", new Distance(1)), new Span("b", new Distance(2.5)) };
        var all = partner.TwiceAll(spans, new Distance(4)).SequenceEqual([new Distance(2), new Distance(5), new Distance(8)]);
        var some = partner.TwiceAll(spans, null).SequenceEqual([new Distance(2), new Distance(5), null]);
        RequireType(all && some, "both-conversions");
        var sent = CSharpRecorder.Failure(() => partner.NextMark(new Mark("pin", -1)));
        var received = CSharpRecorder.Failure(() => partner.WrongMark());
        RequireType(sent == PolyGlueStatus.ConversionFailed && received == PolyGlueStatus.ConversionFailed && await RejectsRecordsAsync(), "invalid-input");
        var later = await partner.LaterMarkAsync(new Mark("late", 2));
        RequireType(partner.KeptMark() == new Mark("pin+", 3) && later == new Mark("late+", 4), "lifetime");
        RequireType(partner.Twice(new Distance(21.5)) == new Distance(43), "separate-module-import");
    }

    // Records of other modules hold a distance that its adapter rejects, in a call and in an async argument and result.
    private async Task<bool> RejectsRecordsAsync()
    {
        var wrong = new Road("A1", new Span("north", new Distance(-1)));
        var sent = CSharpRecorder.Failure(() => partner.Widen(wrong));
        var started = await CSharpRecorder.FailureAsync(() => partner.WrongGaugeAsync(new Gauge(new Width(new Distance(-1)))));
        var received = await CSharpRecorder.FailureAsync(() => partner.WrongGaugeAsync(new Gauge(new Width(new Distance(1)))));
        return new[] { sent, started, received }.All(status => status == PolyGlueStatus.ConversionFailed);
    }

    private void VerifyModules()
    {
        var way = new Road("A1", new Span("north", new Distance(10)));
        var rail = new Rail(new Distance(1.5), new Span("south", new Distance(3)));
        RequireModule(partner.TwiceAll([way.Span, rail.Span], null).SequenceEqual([new Distance(20), new Distance(6), null]), "imports");
        RequireModule(partner.Widen(way) == new Road("A1+", new Span("north", new Distance(20))), "aliases");
        RequireModule(partner.Combine(way, rail) == new Span("north", new Distance(13)), "independent-paths");
        RequireModule(partner.Plan(way, rail) == new Journey(way, rail, new Distance(14.5)), "dependency-graph");
    }

    private void RequireType(bool condition, string name) => recorder.Require(condition, $"external-types.external.{name}", "custom-type");

    private void RequireModule(bool condition, string name) => recorder.Require(condition, $"modules.module.{name}", "input-output");
}
