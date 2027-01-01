using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// Reaches the clerk of a partner through its slot from C# and records each passed case.
internal sealed class CSharpSlotConsumer
{
    private readonly SlotPartner partner;
    private readonly string provider;
    private readonly CSharpRecorder recorder;

    internal CSharpSlotConsumer(SlotPartner partner, string provider)
    {
        this.partner = partner;
        this.provider = provider;
        recorder = new CSharpRecorder(provider);
    }

    internal static bool IsEmpty(Clerk clerk) => !ServiceRegistry.Contains<Clerk>() && CSharpRecorder.Failure(() => clerk.Name()) == PolyGlueStatus.MissingService;

    internal void Verify()
    {
        ServiceRegistry.Clear<Clerk>();
        var clerk = ServiceRegistry.Get<Clerk>();
        Require(IsEmpty(clerk), "missing-service");
        partner.SetClerk(1);
        Require(Holds(clerk, 1), "set");
        partner.SetClerk(2);
        Require(Holds(clerk, 2), "replace");
        partner.ClearClerk();
        Require(IsEmpty(clerk), "clear");
    }

    private bool Holds(Clerk clerk, int number) => ServiceRegistry.Contains<Clerk>() && clerk.Name() == $"{provider}:{number}";

    private void Require(bool condition, string name) => recorder.Require(condition, $"services.slot.{name}", "input-output");
}
