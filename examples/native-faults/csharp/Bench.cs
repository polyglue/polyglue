using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text.Json;
using PolyGlue;
using VaultKit;

namespace VaultChecks;

// Records the latency of calls from C# into the C++ vault through the generated P/Invoke bridge, and of a C++ call back into C#, as evidence without a threshold.
internal sealed class Bench
{
    private const int Warmup = 20000;
    private const int Samples = 5000;

    // Times one call at a time, so the median and tails describe a single crossing of the generated bridge, and counts the C++ allocations of the app binary per call.
    private static Dictionary<string, object> Measure(string name, Action call)
    {
        for (var index = 0; index < Warmup; index++)
        {
            call();
        }

        var durations = new long[Samples];
        var allocationsBefore = FaultControls.Total();

        for (var index = 0; index < Samples; index++)
        {
            var start = Stopwatch.GetTimestamp();
            call();
            durations[index] = (long)Stopwatch.GetElapsedTime(start).TotalNanoseconds;
        }

        var allocations = (double)(FaultControls.Total() - allocationsBefore) / Samples;
        Array.Sort(durations);
        var median = durations[Samples / 2];
        var p95 = durations[Samples * 95 / 100];
        var p99 = durations[Samples * 99 / 100];
        Console.WriteLine($"{name,-36} median {median,8}  p95 {p95,8}  p99 {p99,8}  allocations {allocations:F2}");
        return new Dictionary<string, object> { ["name"] = name, ["median"] = median, ["p95"] = p95, ["p99"] = p99, ["allocations"] = allocations };
    }

    private static void ServiceCall()
    {
        var looked = ServiceRegistry.Get<Vault>();
        looked.Withdraw(40);
        looked.Dispose();
    }

    public void Run(string output)
    {
        FaultControls.Install();
        var vault = ServiceRegistry.Get<Vault>();
        var entry = new Entry("rent", 1200, Kind.Withdrawal, [0, 255, 128], ["home", "monthly"], "paid");
        Audit audit = audited => audited.Label;
        var cases = new List<Dictionary<string, object>>
        {
            Measure("call with a scalar result", () => vault.Withdraw(40)),
            Measure("call with text and a list of text", () => vault.Labels("home ")),
            Measure("call with a record", () => vault.Store(entry)),
            Measure("call back into C#", () => vault.Review(audit)),
            Measure("service slot lookup and call", ServiceCall),
            Measure("take and release an interface reference", () => vault.Branch("north").Dispose()),
        };
        vault.Dispose();
        FaultControls.Clear();
        var report = new Dictionary<string, object> { ["build"] = "release", ["host"] = "csharp", ["runtime"] = RuntimeInformation.FrameworkDescription, ["platform"] = RuntimeInformation.RuntimeIdentifier, ["samples"] = Samples, ["warmup"] = Warmup, ["unit"] = "ns per operation", ["cases"] = cases };
        File.WriteAllText(output, JsonSerializer.Serialize(report) + "\n");
        Console.WriteLine($"Generated C# bridge benchmark recorded {cases.Count} cases");
    }
}
