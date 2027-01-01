#nullable enable

using System;
using System.Threading;
using System.Threading.Tasks;

namespace PolyGlue.Internal;

// One call of native code to a method of a C# object. A method reads its arguments and returns its value, and an async one answers later with its task.
internal sealed unsafe class Request : IDisposable
{
    private readonly nint storedReply;
    private readonly Completion storedCompletion;

    internal Request(WireRequest* request)
    {
        storedReply = request->Reply;
        storedCompletion = request->Completion;
        Arguments = new Reader(request->Arguments);
    }

    internal Reader Arguments { get; }

    // A token for the async method, which is cancelled when its caller cancels.
    internal CancellationToken Cancellation()
    {
        var source = new CancellationTokenSource();
        Signal.Cancelled(storedCompletion, source.Cancel);
        return source.Token;
    }

    internal void Return<T>(T value, Action<Writer, T> write)
    {
        Failure.Require(Writer.Send(value, write, (block, size, failure) => Native.Submit(storedReply, block, size, failure), out var details), details);
    }

    internal void Follow(Task task)
    {
        Follow(task, () => Failure.Require(Native.AsyncComplete(storedCompletion, null, 0, null)));
    }

    internal void Follow<T>(Task<T> task, Action<Writer, T> write)
    {
        Follow(task, () => Complete(task.Result, write));
    }

    public void Dispose()
    {
        foreach (var loan in Arguments.Loans)
        {
            loan.Dispose();
        }
    }

    // The call ends once, when the task has finished.
    private void Follow(Task task, Action complete)
    {
        ArgumentNullException.ThrowIfNull(task);

        task.ContinueWith(finished =>
        {
            try
            {
                finished.GetAwaiter().GetResult();
                complete();
            }
            catch (Exception error)
            {
                Failure.Publish(error, storedCompletion);
            }

            _ = Native.AsyncEnd(storedCompletion, null);
        }, CancellationToken.None, TaskContinuationOptions.ExecuteSynchronously, TaskScheduler.Default);
    }

    private void Complete<T>(T value, Action<Writer, T> write)
    {
        Failure.Require(Writer.Send(value, write, (block, size, failure) => Native.AsyncComplete(storedCompletion, block, size, failure), out var details), details);
    }
}
