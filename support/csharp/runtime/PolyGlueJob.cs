#nullable enable

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;

namespace PolyGlue;

// One async operation native code started on a C# implementation. Its token is cancelled when the caller cancels, and it ends native work exactly once, when the implementation's task finishes.
internal sealed unsafe class PolyGlueJob : PolyGlueReady
{
    private readonly nint native;
    private readonly ulong* output;
    private readonly nint outputValues;
    private readonly CancellationTokenSource source = new();
    private readonly List<IDisposable> kept = [];

    internal PolyGlueJob(nint native, ulong* output, nint outputValues)
    {
        this.native = native;
        this.output = output;
        this.outputValues = outputValues;
        var handle = GCHandle.ToIntPtr(GCHandle.Alloc(this));
        var status = PolyGlueBridge.JobWatch(native, handle);

        // A failed watch never took the handle, so it is freed here. Otherwise native code frees it when the job ends.
        if (status != (uint)PolyGlueStatus.Ok)
        {
            GCHandle.FromIntPtr(handle).Free();
            throw PolyGlueException.From(status);
        }
    }

    internal CancellationToken Token => source.Token;

    // The caller cancelled the operation.
    internal override void Run()
    {
        source.Cancel();
    }

    // Keeps a resource the implementation uses until its task finishes.
    internal T Keep<T>(T item) where T : IDisposable
    {
        kept.Add(item);
        return item;
    }

    // Releases what the job kept when the implementation never started.
    internal void Release()
    {
        foreach (var item in kept)
        {
            item.Dispose();
        }
    }

    internal void Follow(Task task)
    {
        _ = task.ContinueWith(static (completed, state) => ((PolyGlueJob)state!).Settle(completed, null), this, CancellationToken.None, TaskContinuationOptions.ExecuteSynchronously, TaskScheduler.Default);
    }

    internal void Follow<T>(Task<T> task, PolyGlueWrite<T> write)
    {
        _ = task.ContinueWith(static (completed, state) => Settle(completed, ((PolyGlueJob, PolyGlueWrite<T>))state!), (this, write), CancellationToken.None, TaskContinuationOptions.ExecuteSynchronously, TaskScheduler.Default);
    }

    private static void Settle<T>(Task<T> completed, (PolyGlueJob Job, PolyGlueWrite<T> Write) state)
    {
        state.Job.Settle(completed, () => state.Write(completed.Result, state.Job.output, state.Job.outputValues));
    }

    // A cancelled task reports CANCELLED, an implementation's PolyGlueException keeps its failure status, and any other failure is a provider failure.
    private void Settle(Task completed, Action? write)
    {
        Release();
        var status = PolyGlueStatus.Ok;

        try
        {
            completed.GetAwaiter().GetResult();
            write?.Invoke();
        }
        catch (OperationCanceledException)
        {
            status = PolyGlueStatus.Cancelled;
        }
        catch (PolyGlueException error)
        {
            status = error.ProviderStatus;
        }
        catch (Exception)
        {
            status = PolyGlueStatus.ProviderFailed;
        }

        _ = PolyGlueBridge.JobFinish(native, (uint)status);
    }
}
