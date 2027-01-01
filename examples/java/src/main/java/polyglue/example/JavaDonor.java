package polyglue.example;

import java.util.concurrent.CompletableFuture;
import polyglue.example.ledger.Donor;

// A Java donor is a visitor, a synchronous interface, so it answers its nickname at once and pledges asynchronously.
final class JavaDonor implements Donor {
    @Override
    public String nickname() {
        return "Cy";
    }

    @Override
    public CompletableFuture<Long> pledge() {
        return CompletableFuture.completedFuture(500L);
    }
}
