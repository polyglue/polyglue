using System;
using Books;

namespace LedgerChecks;

// A vault that cannot open, so creating it fails and the caller sees why.
public sealed class ClosedVault : Vault
{
    public ClosedVault()
    {
        throw new InvalidOperationException("The vault is sealed");
    }

    public string Open()
    {
        return "open";
    }
}
