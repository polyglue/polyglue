using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// C# as one host of the process. The C++ host calls each action with the name of a host and reads whether it is done.
public static class CSharpHost
{
    private static Clerk? met;

    // Returns one when the action is done, zero when it is not, and minus one after a failure, which it prints.
    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    public static unsafe int Call(byte* action, byte* other)
    {
        try
        {
            return Run(Marshal.PtrToStringUTF8((nint)action), Marshal.PtrToStringUTF8((nint)other)!) ? 1 : 0;
        }
        catch (Exception error)
        {
            Console.Error.WriteLine(error);
            return -1;
        }
    }

    private static bool Run(string? action, string other) => action switch
    {
        "join" => Join(other),
        "verify" => Verify(other),
        "attach" => Attach(other),
        "collect" => Collect(),
        "detach" => Detach(),
        "meet" => Meet(other),
        "miss" => Miss(other),
        _ => throw new ArgumentException($"The C# host has no action {action}"),
    };

    private static bool Join(string host)
    {
        Roster.Join(host, new CSharpPartner());
        Roster.JoinStamps(host, new CSharpStampPartner());
        Roster.JoinModels(host, new CSharpModelPartner());
        Roster.JoinObjects(host, new CSharpObjectPartner());
        Roster.JoinFlows(host, new CSharpFlowPartner());
        Roster.JoinBuffers(host, new CSharpBufferPartner());
        Roster.JoinSlots(host, new CSharpSlotPartner());
        Roster.JoinTravels(host, new CSharpTravelPartner());
        return true;
    }

    private static bool Verify(string provider)
    {
        new CSharpConsumer(Roster.Find(provider), provider).Verify();
        new CSharpStampConsumer(Roster.FindStamps(provider), provider).Verify();
        new CSharpModelConsumer(Roster.FindModels(provider), provider).Verify();
        new CSharpObjectConsumer(Roster.FindObjects(provider), provider).Verify();
        new CSharpSlotConsumer(Roster.FindSlots(provider), provider).Verify();
        VerifyAsync(provider).GetAwaiter().GetResult();
        return true;
    }

    private static async Task VerifyAsync(string provider)
    {
        await new CSharpFlowConsumer(Roster.FindFlows(provider), provider).VerifyAsync();
        await new CSharpBufferConsumer(Roster.FindBuffers(provider), provider).VerifyAsync();
        await new CSharpTravelConsumer(Roster.FindTravels(provider), provider).VerifyAsync();
    }

    private static bool Attach(string host)
    {
        ServiceRegistry.Set<Clerk>(new CSharpClerk(9));
        return ServiceRegistry.Get<Clerk>().Name() == $"{host}:9";
    }

    // Releases the references of the consumers that ended, so their hosts can release the objects.
    private static bool Collect()
    {
        GC.Collect();
        GC.WaitForPendingFinalizers();
        return true;
    }

    // Reports whether C# left the process runtime. Another host can still hold a C# object for a moment.
    private static bool Detach()
    {
        var status = CSharpRecorder.Failure(() => ServiceRegistry.Close(TimeSpan.FromMilliseconds(100)));
        return status is PolyGlueStatus.Ok or PolyGlueStatus.DrainPending ? status == PolyGlueStatus.Ok : throw new PolyGlueException(status);
    }

    // Calls the clerk of a host before it detaches, and Miss finds the slot empty after that.
    private static bool Meet(string provider)
    {
        met = ServiceRegistry.Get<Clerk>();
        return met.Name() == $"{provider}:9";
    }

    private static bool Miss(string provider)
    {
        var clerk = met;
        met = null;
        new CSharpRecorder(provider).Require(clerk is not null && CSharpSlotConsumer.IsEmpty(clerk), "services.slot.host-detach", "input-output");
        return true;
    }
}
