#nullable enable

using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;

namespace PolyGlue;

// The managed entry points native code calls, registered once per process before the first call. No exception crosses into native code.
internal static unsafe class PolyGlueHost
{
    private static readonly uint Attached = Attach();

    internal static void EnsureReady()
    {
        PolyGlueException.Check(Attached);
    }

    private static uint Attach()
    {
        if (PolyGlueBridge.NativeAbi() != PolyGlueBridge.Abi)
        {
            return (uint)PolyGlueStatus.IncompatibleAbi;
        }

        var contract = PolyGlueLibrary.CheckContract();

        if (contract != (uint)PolyGlueStatus.Ok)
        {
            return contract;
        }

        return PolyGlueBridge.Attach(&Dispatch, &Release, &Ready);
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static uint Dispatch(nint key, uint operation, ulong* input, nint inputValues, ulong* output, nint outputValues)
    {
        try
        {
            var provider = (PolyGlueProvider)GCHandle.FromIntPtr(key).Target!;
            return (uint)provider.Dispatcher.Dispatch(provider.Implementation, operation, input, inputValues, output, outputValues);
        }
        catch (PolyGlueException error)
        {
            // An implementation reports a failure status of its own, and any other code becomes a provider failure.
            var status = error.Status;
            return status > PolyGlueStatus.Ok && status <= PolyGlueStatus.ProviderFailed ? (uint)status : (uint)PolyGlueStatus.ProviderFailed;
        }
        catch (Exception)
        {
            return (uint)PolyGlueStatus.ProviderFailed;
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void Release(nint key)
    {
        GCHandle.FromIntPtr(key).Free();
    }

    // A watched operation settled. Its result is taken on the thread pool, never inside the native notification.
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void Ready(nint key)
    {
        var settlement = (PolyGlueSettlement)GCHandle.FromIntPtr(key).Target!;
        ThreadPool.UnsafeQueueUserWorkItem(static item => item.Settle(), settlement, false);
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static uint Deliver(nint state, ulong* words, nint values)
    {
        try
        {
            var settlement = (PolyGlueSettlement)GCHandle.FromIntPtr(state).Target!;
            settlement.Deliver(words, values);
            return (uint)PolyGlueStatus.Ok;
        }
        catch (PolyGlueException error)
        {
            return (uint)error.Status;
        }
        catch (Exception)
        {
            return (uint)PolyGlueStatus.InvalidDescriptor;
        }
    }
}
