#nullable enable

using System;

namespace PolyGlue;

// Runs the app adapters that convert external types.
internal static class PolyGlueConversion
{
    // A PolyGlueException passes through, and any other failure of the adapter becomes a PolyGlueException with the ConversionFailed status that keeps its message.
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
