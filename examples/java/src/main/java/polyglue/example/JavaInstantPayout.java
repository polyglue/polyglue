package polyglue.example;

import java.util.concurrent.CompletableFuture;
import polyglue.example.ledger.InstantPayout;

// A Java instant payout. Passed or stored as a payout, it still binds as an instant payout, so C++ casts it down.
final class JavaInstantPayout implements InstantPayout {
    @Override
    public CompletableFuture<Long> wire(long cents) {
        return CompletableFuture.supplyAsync(() -> cents - 10);
    }

    @Override
    public CompletableFuture<String> receipt() {
        return CompletableFuture.completedFuture("sent");
    }

    @Override
    public int fee() {
        return 10;
    }
}
