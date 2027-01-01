#nullable enable

using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// The one attachment of C# in the process runtime. The first use opens it, and it is the scope of every C# object that native code holds and the holder of every ticket that C# keeps.
internal static unsafe class Attachment
{
    private const uint AnyThread = 1;
    private static readonly object Gate = new();
    private static Token scope;

    internal static Token Scope
    {
        get
        {
            lock (Gate)
            {
                if (scope.IsEmpty)
                {
                    scope = Open();
                }

                return scope;
            }
        }
    }

    internal static Token Context
    {
        get
        {
            Require();
            Token context = default;
            Failure.Require(Native.RuntimeContext(&context, null));
            return context;
        }
    }

    // Opens the app binary before the first call and checks that it belongs to the generated code.
    internal static void Require()
    {
        if (!Library.IsOpen)
        {
            throw new PolyGlueException(PolyGlueStatus.MissingBinary, $"PolyGlue could not load the app binary {Binary.File}");
        }

        Contracts.Require();
        Creators.Bind();
    }

    // Closes the attachment and waits until native code released every C# object. A later call goes on waiting after DrainPending, and the next use opens a new attachment.
    internal static void Close(TimeSpan timeout)
    {
        Require();
        var closing = scope;

        if (closing.IsEmpty)
        {
            return;
        }

        var status = Native.AttachmentClose(closing, null);

        if (status == PolyGlueStatus.DrainPending)
        {
            status = Native.AttachmentAwaitClosed(closing, (ulong)timeout.TotalMilliseconds, null);
        }

        lock (Gate)
        {
            // Another thread that closed the same attachment may have released it first.
            if (scope != closing)
            {
                return;
            }

            Failure.Require(status);
            Failure.Require(Native.AttachmentRelease(closing, null));
            scope = default;
        }
    }

    private static Token Open()
    {
        var executor = new Executor { AbiVersion = Native.AbiVersion, Size = (uint)sizeof(Executor), IsCurrent = &IsCurrent };
        Token attachment = default;
        Failure.Require(Native.ContextAttach(Context, &executor, AnyThread, &attachment, null));
        return attachment;
    }

    // The CLR attaches a native thread by itself, so C# runs on every thread.
    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static byte IsCurrent(nint cookie)
    {
        return 1;
    }
}
