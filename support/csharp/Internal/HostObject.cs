#nullable enable

using System;

namespace PolyGlue.Internal;

// A C# object that native code holds, with the function that calls its methods. It lives until its last owner has gone.
internal sealed class HostObject(object target, Action<uint, Request> call)
{
    internal object Target { get; } = target;
    internal Action<uint, Request> Call { get; } = call;
}
