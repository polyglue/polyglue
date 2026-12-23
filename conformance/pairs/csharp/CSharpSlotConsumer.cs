using System.Threading;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// Reaches the clerk of a partner through its slot from C# and records each passed case.
internal sealed class CSharpSlotConsumer
{
    private readonly SlotPartner partner;
    private readonly string provider;
    private readonly CSharpRecorder recorder;
    private int signals;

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
        var watching = ServiceRegistry.Observe<Clerk>(() => Interlocked.Increment(ref signals));
        var watched = Signaled(0);
        partner.SetClerk(1);
        var set = Signaled(1);
        Require(Holds(clerk, 1), "set");
        partner.NotifyClerk();
        var notified = Signaled(2);
        partner.SetClerk(2);
        Require(Holds(clerk, 2), "replace");
        watching.Dispose();
        var count = Volatile.Read(ref signals);
        partner.ClearClerk();
        Require(watched && set && notified && Volatile.Read(ref signals) == count, "observe");
        Require(IsEmpty(clerk), "clear");
    }

    private bool Holds(Clerk clerk, int number) => ServiceRegistry.Contains<Clerk>() && clerk.Name() == $"{provider}:{number}";

    // The first signal comes when the observation starts, and each later one after a change. It waits up to ten seconds.
    private bool Signaled(int count) => SpinWait.SpinUntil(() => Volatile.Read(ref signals) > count, 10_000);

    private void Require(bool condition, string name) => recorder.Require(condition, $"services.slot.{name}", "input-output");
}
