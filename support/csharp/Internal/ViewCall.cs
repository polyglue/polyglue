#nullable enable

using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// Makes a call while the runtime keeps the bytes of its views in place. The runtime gives the address of each view only inside a function, so the call runs inside the last of them.
internal unsafe struct ViewCall
{
    private readonly delegate* unmanaged[Cdecl]<WireCall*, PolyGlueStatus> storedFunction;
    private readonly WireCall* storedCall;
    private readonly View* storedViews;
    private readonly int storedCount;
    private int storedNext;
    private PolyGlueStatus storedStatus;

    private ViewCall(delegate* unmanaged[Cdecl]<WireCall*, PolyGlueStatus> function, WireCall* call, View* views, int count)
    {
        storedFunction = function;
        storedCall = call;
        storedViews = views;
        storedCount = count;
    }

    internal static PolyGlueStatus Run(delegate* unmanaged[Cdecl]<WireCall*, PolyGlueStatus> function, WireCall* call, List<View> views)
    {
        if (views.Count == 0)
        {
            return function(call);
        }

        fixed (View* first = CollectionsMarshal.AsSpan(views))
        {
            var state = new ViewCall(function, call, first, views.Count);
            Next(&state);
            return state.storedStatus;
        }
    }

    private static void Next(ViewCall* state)
    {
        if (state->storedNext == state->storedCount)
        {
            state->storedStatus = state->storedFunction(state->storedCall);
            return;
        }

        var view = state->storedViews[state->storedNext];
        var status = view.Writable ? Native.DataWrite(view.Data, &Enter, (nint)state, null) : Native.DataRead(view.Data, &Enter, (nint)state, null);

        // The runtime refused the bytes, so the call never ran.
        if (status != PolyGlueStatus.Ok)
        {
            state->storedStatus = status;
        }
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static PolyGlueStatus Enter(nint cookie, BytesView bytes)
    {
        var state = (ViewCall*)cookie;
        var target = state->storedCall->Arguments.Data + state->storedViews[state->storedNext++].Position;
        Unsafe.WriteUnaligned(target, (ulong)bytes.Data);
        Unsafe.WriteUnaligned(target + sizeof(ulong), bytes.Size);
        Next(state);
        return PolyGlueStatus.Ok;
    }
}
