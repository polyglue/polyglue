using System;
using System.Threading;
using System.Threading.Tasks;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// The partner that C# implements for interface references and callbacks.
internal sealed class CSharpObjectPartner : ObjectPartner
{
    private Step? keptStep;
    private Step? lateStep;

    public Counter CreateCounter(string label, int start) => new CSharpCounter(label, start);

    public NamedCounter CreateNamed(string label, string owner) => new CSharpNamedCounter(label, owner);

    public Counter EchoCounter(Counter counter) => counter;

    public Counter EchoNamed(NamedCounter counter) => counter;

    public string UseCounter(Counter counter, int amount) => $"{counter.Label()}:{counter.Add(amount)}";

    public string UseNamed(NamedCounter counter, int amount) => $"{counter.Label()}:{counter.Owner()}:{counter.Add(amount)}";

    public int CallScoped(Step step)
    {
        lateStep = step;
        return step(1) + step(2) + step(3);
    }

    public bool RefusesLateStep() => Refuses(Present(lateStep));

    public void Keep(Step step)
    {
        keptStep = step;
    }

    public int CallKept(int value) => Present(keptStep)(value);

    public void Forget()
    {
        keptStep = null;
    }

    public bool CallOnce(Step step, int value)
    {
        step(value);
        return Refuses(step);
    }

    // A long-running task gets a thread of its own.
    public int CallFromThread(Step step, int value) => Task.Factory.StartNew(() => step(value), CancellationToken.None, TaskCreationOptions.LongRunning, TaskScheduler.Default).GetAwaiter().GetResult();

    public Step CreateStep(int amount) => value => value + amount;

    private static Step Present(Step? step) => step ?? throw new InvalidOperationException("The C# partner holds no step");

    private static bool Refuses(Step step) => CSharpRecorder.Failure(() => step(1)) != PolyGlueStatus.Ok;
}
