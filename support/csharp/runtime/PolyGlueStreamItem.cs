#nullable enable

using System;

namespace PolyGlue;

// Decodes the item of one stream event while native code keeps the event alive.
internal sealed unsafe class PolyGlueStreamItem<T> : PolyGlueReceiver
{
    private readonly PolyGlueDecoder<T> decoder;

    internal PolyGlueStreamItem(PolyGlueDecoder<T> decoder)
    {
        this.decoder = decoder;
    }

    internal T? Item { get; private set; }

    public Exception? Failure { get; set; }

    public void Deliver(ulong* words, nint values)
    {
        Item = decoder(words, values);
    }
}
