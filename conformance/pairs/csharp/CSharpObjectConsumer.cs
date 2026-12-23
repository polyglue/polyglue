using System;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// Exchanges objects and callbacks with a partner from C# and records each passed case.
internal sealed class CSharpObjectConsumer
{
    private readonly ObjectPartner partner;
    private readonly CSharpRecorder recorder;

    internal CSharpObjectConsumer(ObjectPartner partner, string provider)
    {
        this.partner = partner;
        recorder = new CSharpRecorder(provider);
    }

    internal void Verify()
    {
        VerifyOwnObjects();
        VerifyCreatedObjects();
        VerifyInheritance();
        VerifyCallbacks();
    }

    // The caller implements these counters and the partner uses them.
    private void VerifyOwnObjects()
    {
        var own = new CSharpCounter("till", 5);
        var other = new CSharpCounter("door", 50);
        RequireInput(partner.UseCounter(own, 2) == "till:7", "both-directions");
        RequireInput(own.Total == 7 && other.Total == 50, "identity");
        RequireRoundTrip(partner.EchoCounter(own).Add(3) == 10 && own.Total == 10 && other.Total == 50, "identity");
    }

    // The partner implements these counters and the caller uses them.
    private void VerifyCreatedObjects()
    {
        var first = partner.CreateCounter("one", 1);
        var second = partner.CreateCounter("two", 100);
        RequireInput(first.Label() == "one" && second.Label() == "two", "factory");
        RequireInput(first.Add(1) == 2 && second.Add(1) == 101 && first.Add(1) == 3, "multiple-objects");
        RequireRoundTrip(partner.EchoCounter(first).Add(1) == 4 && first.Add(1) == 5, "factory");
        RequireRoundTrip(partner.EchoCounter(second).Add(1) == 102 && first.Add(1) == 6, "multiple-objects");
        RequireRoundTrip(partner.UseCounter(first, 4) == "one:10" && first.Add(1) == 11, "both-directions");
    }

    // A derived counter returns as its base, and a C# cast finds the derived interface again.
    private void VerifyInheritance()
    {
        var own = new CSharpNamedCounter("desk", "Ana");
        RequireInput(partner.UseNamed(own, 4) == "desk:Ana:4" && own.Add(1) == 5, "inheritance");
        var created = partner.CreateNamed("safe", "Bia");
        var echoed = partner.EchoNamed(created);
        RequireRoundTrip(echoed.Add(6) == 6 && created.Add(1) == 7 && echoed is NamedCounter named && named.Owner() == "Bia" && partner.CreateCounter("one", 1) is not NamedCounter, "inheritance");
    }

    private void VerifyCallbacks()
    {
        var calls = 0;
        var thread = 0;
        Step step = value =>
        {
            ++calls;
            thread = Environment.CurrentManagedThreadId;
            return value + 10;
        };
        RequireCallback(partner.CallScoped(step) == 36 && calls == 3 && partner.RefusesLateStep() && calls == 3, "scoped");
        partner.Keep(step);
        var kept = partner.CallKept(7) == 17 && calls == 4;
        partner.Forget();
        RequireCallback(kept && CSharpRecorder.Failure(() => partner.CallKept(7)) != PolyGlueStatus.Ok && calls == 4, "retained");
        RequireCallback(partner.CallOnce(step, 1) && calls == 5, "one-shot");
        RequireCallback(partner.CallFromThread(step, 8) == 18 && calls == 6 && thread != Environment.CurrentManagedThreadId, "thread-affinity");
        var created = partner.CreateStep(20);
        RequireCallback(created(2) == 22 && partner.CallScoped(created) == 66, "return-values");
    }

    private void RequireInput(bool condition, string name) => recorder.Require(condition, $"interfaces.interface.{name}", "input-output");

    private void RequireRoundTrip(bool condition, string name) => recorder.Require(condition, $"interfaces.interface.{name}", "round-trip");

    private void RequireCallback(bool condition, string name) => recorder.Require(condition, $"callbacks.callback.{name}", "callback-and-stream");
}
