#nullable enable

using System;
using System.Collections.Generic;

namespace PolyGlue;

// Compares business results by their branch, then by the comparer of that branch.
internal sealed class PolyGlueResultComparer<TSuccess, TFailure>(IEqualityComparer<TSuccess> values, IEqualityComparer<TFailure> errors) : IEqualityComparer<PolyGlueResult<TSuccess, TFailure>?>
{
    public bool Equals(PolyGlueResult<TSuccess, TFailure>? left, PolyGlueResult<TSuccess, TFailure>? right)
    {
        if (left is null || right is null || left.IsSuccess != right.IsSuccess)
        {
            return ReferenceEquals(left, right);
        }

        return left.IsSuccess ? values.Equals(left.Value, right.Value) : errors.Equals(left.Error, right.Error);
    }

    public int GetHashCode(PolyGlueResult<TSuccess, TFailure> value)
    {
        var hash = new HashCode();
        hash.Add(value.IsSuccess);

        if (value.IsSuccess)
        {
            hash.Add(value.Value, values);
        }
        else
        {
            hash.Add(value.Error, errors);
        }

        return hash.ToHashCode();
    }
}
