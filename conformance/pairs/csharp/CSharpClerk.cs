using Conformance.Pairs;

namespace Conformance.CSharp;

// The clerk that C# implements.
internal sealed class CSharpClerk : Clerk
{
    private readonly int number;

    internal CSharpClerk(int number)
    {
        this.number = number;
    }

    public string Name() => $"csharp:{number}";
}
