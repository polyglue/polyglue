package polyglue.example;

import polyglue.example.ledger.Vault;

// The IDL names this vault with @java.implementation, and its constructor fails, so the first call through the empty Vault slot reports this message.
public final class ClosedVault implements Vault {
    public ClosedVault() {
        throw new IllegalStateException("The vault is sealed 🔒");
    }

    @Override
    public int open() {
        return 1;
    }
}
