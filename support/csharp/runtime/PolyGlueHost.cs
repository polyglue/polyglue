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

    internal static uint Status => Attached;

    internal static void EnsureReady()
    {
        if (Attached == (uint)PolyGlueStatus.MissingBinary)
        {
            throw new PolyGlueException(PolyGlueStatus.MissingBinary, $"PolyGlue could not load the app binary {PolyGlueBinary.File}");
        }

        PolyGlueException.Check(Attached);
    }

    // The app binary is opened before any entry point is bound, so a missing file becomes a status instead of a type initialization failure. The search follows the platform loader from the assembly's directory.
    private static uint Attach()
    {
        if (!NativeLibrary.TryLoad(PolyGlueBinary.Name, typeof(PolyGlueHost).Assembly, null, out _))
        {
            return (uint)PolyGlueStatus.MissingBinary;
        }

        if (PolyGlueBridge.NativeAbi() != PolyGlueBridge.Abi)
        {
            return (uint)PolyGlueStatus.IncompatibleAbi;
        }

        return PolyGlueBridge.Attach(&Dispatch, &Start, &Release, &Ready, &Signal, &Create);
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
            return (uint)error.ProviderStatus;
        }
        catch (Exception)
        {
            return (uint)PolyGlueStatus.ProviderFailed;
        }
    }

    // Starts an async operation on a C# implementation. Native code ends the job itself unless this returns OK, so a job that never started releases what it kept.
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static uint Start(nint key, uint operation, ulong* input, nint inputValues, nint job, ulong* output, nint outputValues)
    {
        PolyGlueJob? started = null;

        try
        {
            var provider = (PolyGlueProvider)GCHandle.FromIntPtr(key).Target!;
            started = new PolyGlueJob(job, output, outputValues);
            provider.Dispatcher.Start(provider.Implementation, operation, input, inputValues, started);
            return (uint)PolyGlueStatus.Ok;
        }
        catch (PolyGlueException error)
        {
            started?.Release();
            return (uint)error.ProviderStatus;
        }
        catch (Exception)
        {
            started?.Release();
            return (uint)PolyGlueStatus.ProviderFailed;
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void Release(nint key)
    {
        GCHandle.FromIntPtr(key).Free();
    }

    // Native code found the service slot of a C# implementation empty. The creation runs on that thread, and its failure reaches the caller as owned details.
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static uint Create(byte* identity, nuint identitySize, nint details)
    {
        var service = System.Text.Encoding.UTF8.GetString(identity, checked((int)identitySize));
        var (status, message) = PolyGlueCreators.Create(service);

        if (status == PolyGlueStatus.Ok)
        {
            return (uint)status;
        }

        var text = System.Text.Encoding.UTF8.GetBytes(message);

        fixed (byte* bytes = text)
        {
            PolyGlueBridge.ErrorCreate((uint)status, identity, identitySize, bytes, (nuint)text.Length, details);
        }

        return (uint)status;
    }

    // A watched operation settled or an observed token was cancelled. The work runs on the thread pool, never inside the native notification.
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void Ready(nint key)
    {
        var ready = (PolyGlueReady)GCHandle.FromIntPtr(key).Target!;
        ThreadPool.UnsafeQueueUserWorkItem(static item => item.Run(), ready, false);
    }

    // A service slot changed. The listener runs on the thread that changed it, and a listener that throws reaches .NET's unhandled exception handling on the thread pool, never native code.
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void Signal(nint key)
    {
        ((ServiceChanges)GCHandle.FromIntPtr(key).Target!).Signal();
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
