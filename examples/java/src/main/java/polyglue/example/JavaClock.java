package polyglue.example;

import java.time.Duration;
import java.time.Instant;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.Flow;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;
import polyglue.example.ledger.Clock;
import polyglue.example.ledger.Label;
import polyglue.example.ledger.Notifier;
import polyglue.example.ledger.Progress;
import polyglue.example.ledger.Seat;
import polyglue.example.ledger.Snapshot;
import polyglue.support.CancellationToken;
import polyglue.support.PolyGlueData;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;

// The IDL names this clock with @java.implementation, so the first C++ call through the empty Clock slot creates it. It answers later on another thread, so C++ waits for a Java future that another thread completes.
public final class JavaClock implements Clock {
    private static final Instant NOW = Instant.parse("2026-12-01T10:15:30.123456Z");
    private static final AtomicInteger CREATED = new AtomicInteger();
    private static final AtomicBoolean IDLING = new AtomicBoolean();
    private static final AtomicBoolean IDLED = new AtomicBoolean();
    private static final AtomicReference<PolyGlueData> DEVELOPED = new AtomicReference<>();
    private static final AtomicReference<List<PolyGlueData>> MOUNTED = new AtomicReference<>(List.of());
    private static final AtomicReference<PolyGlueData> FRESH = new AtomicReference<>();

    public JavaClock() {
        CREATED.incrementAndGet();
    }

    // The shared photo the last develop call kept after it returned.
    static PolyGlueData developed() {
        return DEVELOPED.get();
    }

    // The shared photos the last mount call kept after it returned.
    static List<PolyGlueData> mounted() {
        return MOUNTED.get();
    }

    // The new photo the last mount call returned, which only the clock still owns once C++ drops the result.
    static PolyGlueData freshPrint() {
        return FRESH.get();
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

    // Answers on another thread with the notifier of the seat.
    @Override
    public CompletableFuture<List<Notifier>> assign(Seat seat) {
        return CompletableFuture.supplyAsync(() -> List.of(seat.notifier()));
    }

    // Keeps the shared photos of the snapshots C++ passed after the operation ends, and answers on another thread with the last snapshot mounted.
    @Override
    public CompletableFuture<Snapshot> mount(List<Snapshot> snapshots) {
        MOUNTED.set(snapshots.stream().map(Snapshot::photo).toList());
        Snapshot last = snapshots.isEmpty() ? null : snapshots.get(snapshots.size() - 1);
        PolyGlueData fresh = last == null ? null : PolyGlueData.copyOf(last.photo().toByteArray());
        FRESH.set(fresh);
        return CompletableFuture.supplyAsync(() -> last == null ? null : new Snapshot(last.label() + " mounted", fresh));
    }

    // Completes with a Java progress callback that C++ owns.
    @Override
    public CompletableFuture<Progress> pacing(int step) {
        return CompletableFuture.supplyAsync(() -> (done, total) -> done + step <= total);
    }

    // The one-shot C++ label works once until this operation completes, so the second call reports InvalidState.
    @Override
    public CompletableFuture<String> name(Label label, String text) {
        return CompletableFuture.supplyAsync(() -> {
            String first = label.invoke(text);

            try {
                label.invoke(text);
                return "invoked twice";
            } catch (PolyGlueRuntimeError failure) {
                return failure.getStatus() == PolyGlueStatus.InvalidState ? first : "unexpected status";
            }
        });
    }

    @Override
    public CompletableFuture<Integer> probe(int steps, Progress progress) {
        return CompletableFuture.supplyAsync(() -> progress == null ? -1 : (int) java.util.stream.IntStream.rangeClosed(1, steps).filter(done -> progress.invoke(done, steps)).count());
    }

    @Override
    public CompletableFuture<List<Label>> lineup(List<String> prefixes) {
        return CompletableFuture.supplyAsync(() -> prefixes.stream().<Label>map(prefix -> text -> prefix + text).toList());
    }

    // Reports each step to the C++ callback from another thread. The callback stays valid until this operation completes.
    @Override
    public CompletableFuture<Integer> pace(int steps, Progress progress) {
        return CompletableFuture.supplyAsync(() -> {
            int done = 0;

            while (done < steps && progress.invoke(done + 1, steps)) {
                done++;
            }

            return done;
        });
    }

    // Keeps the shared photo C++ passed and answers on another thread with a new photo one brighter.
    @Override
    public CompletableFuture<PolyGlueData> develop(PolyGlueData photo) {
        DEVELOPED.set(photo);
        return CompletableFuture.supplyAsync(() -> {
            byte[] bytes = photo.toByteArray();

            for (int index = 0; index < bytes.length; index++) {
                bytes[index] += 1;
            }

            return PolyGlueData.copyOf(bytes);
        });
    }

    // Idles on another thread until the caller cancels the token it declared, which stays valid until the returned future completes.
    @Override
    public CompletableFuture<Boolean> idle(CancellationToken token) {
        return CompletableFuture.supplyAsync(() -> {
            IDLING.set(true);

            while (!token.isCancelled()) {
                Thread.onSpinWait();
            }

            IDLED.set(true);
            return true;
        });
    }

    static void resetIdling() {
        IDLING.set(false);
        IDLED.set(false);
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
