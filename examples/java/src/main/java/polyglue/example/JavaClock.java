package polyglue.example;

import java.time.Duration;
import java.time.Instant;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.Flow;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicInteger;
import polyglue.example.ledger.Clock;
import polyglue.support.CancellationToken;

// The IDL names this clock with @java.implementation, so the first C++ call through the empty Clock slot creates it. It answers later on another thread, so C++ waits for a Java future that another thread completes.
public final class JavaClock implements Clock {
    private static final Instant NOW = Instant.parse("2026-12-01T10:15:30.123456Z");
    private static final AtomicInteger CREATED = new AtomicInteger();
    private static final AtomicBoolean IDLING = new AtomicBoolean();
    private static final AtomicBoolean IDLED = new AtomicBoolean();

    public JavaClock() {
        CREATED.incrementAndGet();
    }

    // How many clocks were created, so the checks can prove the slot created exactly one.
    static int created() {
        return CREATED.get();
    }

    @Override
    public Instant now() {
        return NOW;
    }

    @Override
    public CompletableFuture<Instant> later(Duration by) {
        return CompletableFuture.supplyAsync(() -> NOW.plus(by));
    }

    // Idles on another thread until the caller cancels the token it declared, which stays valid until the returned future completes.
    @Override
    public CompletableFuture<Boolean> idle(CancellationToken token) {
        IDLING.set(true);
        return CompletableFuture.supplyAsync(() -> {
            while (!token.isCancelled()) {
                Thread.onSpinWait();
            }

            IDLED.set(true);
            return true;
        });
    }

    // Whether a clock started idling, and whether it then saw its declared token cancelled.
    static boolean idling() {
        return IDLING.get();
    }

    static boolean idled() {
        return IDLED.get();
    }

    // The publisher is ready on another thread, and C++ then reads ticks 1 to count from it.
    @Override
    public CompletableFuture<Flow.Publisher<Long>> ticks(int count) {
        return CompletableFuture.supplyAsync(() -> new CountingPublisher<>(count, index -> index + 1, null));
    }
}
