using System;
using System.Threading.Tasks;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// Compares the answers of one partner and records each passed case.
internal sealed class CSharpRecorder
{
    private readonly string provider;

    internal CSharpRecorder(string provider)
    {
        this.provider = provider;
    }

    internal void Run<T>((string Id, T Value)[] table, Func<T, T> next, Func<T, T> echo)
    {
        foreach (var (id, value) in table)
        {
            Require(CSharpCases.Same(next(value), CSharpCases.Follow(table, value)), id, "input-output");
            Require(CSharpCases.Same(echo(value), value), id, "round-trip");
        }
    }

    internal static PolyGlueStatus Failure(Action operation)
    {
        try
        {
            operation();
        }
        catch (PolyGlueException error)
        {
            return error.Status;
        }

        return PolyGlueStatus.Ok;
    }

    internal static async Task<PolyGlueStatus> FailureAsync(Func<Task> operation)
    {
        try
        {
            await operation();
        }
        catch (PolyGlueException error)
        {
            return error.Status;
        }

        return PolyGlueStatus.Ok;
    }

    internal void Require(bool condition, string id, string usage)
    {
        if (!condition)
        {
            throw new InvalidOperationException($"{id} {usage} csharp->{provider} returned another value");
        }

        // A value without a name is only checked, because its case has one more value after it.
        if (id.Length > 0)
        {
            Roster.Passed(id, usage, "csharp", provider);
        }
    }
}
