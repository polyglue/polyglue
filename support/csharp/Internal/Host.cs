#nullable enable

using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// Gives C# objects to native code and receives the calls it makes to them. No exception crosses into native code.
internal static unsafe class Host
{
    private static readonly WireHost* Functions = Create();

    // Makes an owner of the object through a function of its module. The object stays with C# when the function fails.
    internal static Ticket Implement(string function, HostObject target)
    {
        Attachment.Require();
        var handle = GCHandle.Alloc(target);
        var request = new WireObject { Host = Functions, Object = GCHandle.ToIntPtr(handle) };
        PolyGlueStatus status;

        try
        {
            request.Attachment = Attachment.Scope;
            status = ((delegate* unmanaged[Cdecl]<WireObject*, PolyGlueStatus>)Library.Function(function))(&request);
        }
        catch (Exception)
        {
            handle.Free();
            throw;
        }

        if (status != PolyGlueStatus.Ok)
        {
            handle.Free();
            throw Failure.Read(status, request.Details);
        }

        return new Ticket(request.Owner, TicketKind.Provider);
    }

    // The object behind an owner when C# implements it, or null when another language does.
    internal static object? Find(ulong host, ulong target)
    {
        return (WireHost*)host == Functions ? ((HostObject)GCHandle.FromIntPtr((nint)target).Target!).Target : null;
    }

    // Native code may call until the process ends, so the functions are never freed.
    private static WireHost* Create()
    {
        var functions = (WireHost*)NativeMemory.Alloc((nuint)sizeof(WireHost));
        *functions = new WireHost { Call = &Call, Destroy = &Destroy };
        return functions;
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static PolyGlueStatus Call(WireRequest* wire)
    {
        try
        {
            using var request = new Request(wire);
            ((HostObject)GCHandle.FromIntPtr(wire->Object).Target!).Call(wire->Method, request);
            return PolyGlueStatus.Ok;
        }
        catch (Exception error)
        {
            return Failure.Publish(error, &wire->Details);
        }
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static void Destroy(nint target)
    {
        GCHandle.FromIntPtr(target).Free();
    }
}
