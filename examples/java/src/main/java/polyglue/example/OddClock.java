package polyglue.example;

import java.time.Duration;
import java.time.Instant;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import polyglue.example.ledger.Label;

// A clock whose answers a check decides, so the check can make them wait, fail or refuse to cross.
final class OddClock extends JavaClock {
    private final CompletableFuture<Instant> storedLater;
    private final List<Label> storedLineup;

    OddClock(CompletableFuture<Instant> later, List<Label> lineup) {
        storedLater = later;
        storedLineup = lineup;
    }

    @Override
    public CompletableFuture<Instant> later(Duration by) {
        return storedLater;
    }

    @Override
    public CompletableFuture<List<Label>> lineup(List<String> prefixes) {
        return CompletableFuture.completedFuture(storedLineup);
    }
}
