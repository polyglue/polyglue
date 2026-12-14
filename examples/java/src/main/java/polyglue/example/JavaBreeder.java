package polyglue.example;

import java.util.List;
import java.util.concurrent.Flow;
import polyglue.example.ledger.Breeder;
import polyglue.example.ledger.Walk;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;

// Returns Java publishers that C++ reads as streams.
public final class JavaBreeder implements Breeder {
    private final CountingPublisher<Long> storedEndless = new CountingPublisher<>(Long.MAX_VALUE, index -> index + 1, null);

    // Whether C++ cancelled the endless publisher.
    boolean stopped() {
        return storedEndless.cancelled();
    }

    @Override
    public Flow.Publisher<Walk> litter(int count) {
        return new CountingPublisher<>(count, index -> new Walk("pup " + index, (int) index, List.of(), null), null);
    }

    @Override
    public Flow.Publisher<String> names() {
        List<String> names = List.of("Rex", "", "\u00c9t\u00e9");
        return new CountingPublisher<>(names.size(), index -> names.get((int) index), null);
    }

    @Override
    public Flow.Publisher<Integer> failing() {
        return new CountingPublisher<>(1, index -> 1, new PolyGlueRuntimeError(PolyGlueStatus.InvalidState));
    }

    @Override
    public Flow.Publisher<Long> endless() {
        return storedEndless;
    }
}
