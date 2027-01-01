using Conformance.Pairs;

namespace Conformance.CSharp;

// A counter with an owner that C# implements.
internal sealed class CSharpNamedCounter : NamedCounter
{
    private readonly string label;
    private readonly string owner;
    private int total;

    internal CSharpNamedCounter(string label, string owner)
    {
        this.label = label;
        this.owner = owner;
    }

    public string Label() => label;

    public string Owner() => owner;

    public int Add(int amount) => total += amount;
}
