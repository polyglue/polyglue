#nullable enable

using System;

namespace PolyGlue.Internal;

// Runs an adapter of the app, whose failure becomes a ConversionFailed that names the reason.
internal static class Conversion
{
    internal static TTarget Convert<TSource, TTarget>(Func<TSource, TTarget> convert, TSource value)
    {
        try
        {
            return convert(value);
        }
        catch (Exception error) when (error is not PolyGlueException)
        {
            throw new PolyGlueException(PolyGlueStatus.ConversionFailed, error.Message);
        }
    }
}
