using Conformance.Pairs;

namespace Conformance.CSharp;

// A counter that C# implements.
internal sealed class CSharpCounter : Counter
{
    private readonly string label;

    internal CSharpCounter(string label, int start)
    {
        this.label = label;
        Total = start;
    }

    internal int Total { get; private set; }

    public string Label() => label;

    public int Add(int amount) => Total += amount;
}
