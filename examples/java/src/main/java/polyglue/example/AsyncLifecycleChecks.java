package polyglue.example;

import polyglue.support.PolyGlue;
import java.time.Duration;
import java.time.Instant;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.Future;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import java.util.function.BooleanSupplier;
import polyglue.example.ledger.Checks;
import polyglue.example.ledger.Clock;
import polyglue.example.ledger.Label;
import polyglue.example.ledger.Row;
import polyglue.example.ledger.Seat;
import polyglue.example.ledger.Usher;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import polyglue.support.ServiceRegistry;

// Ends the operations of Java implementations the hard way: their caller leaves, they fail, or their value refuses to cross half way. A clock and an usher from their service slots cross native code twice, so Java plays both sides.
final class AsyncLifecycleChecks {
    private AsyncLifecycleChecks() {}

    static void verify() throws InterruptedException, TimeoutException {
        Map<String, Long> before = settled();
        CompletableFuture<Instant> running = new CompletableFuture<>();
        CompletableFuture<Instant> abandoned = relay(running).later(Duration.ZERO);
        check(!running.isDone(), "The Java clock is still running");
        abandoned.cancel(true);
        await(running::isCancelled, "Cancelling a call cancels the future of the Java implementation that runs it");

        verifyRace();

        PolyGlueRuntimeError stopped = failure(relay(CompletableFuture.failedFuture(new IllegalStateException("The clock stopped"))).later(Duration.ZERO));
        check(stopped.getStatus() == PolyGlueStatus.ProviderFailed && "ledger.Clock.later".equals(stopped.getDetails().getOperation()) && "provider".equals(stopped.getDetails().getPhase()) && "The clock stopped".equals(stopped.getMessage()), "A failed Java future reaches its caller with its operation and message");
        check("ledger.Clock.later|provider|The clock stopped".equals(Checks.failed(new OddClock(CompletableFuture.failedFuture(new IllegalStateException("The clock stopped")), List.of()))), "C++ reads the operation, phase and message of a failed Java future");
        PolyGlueRuntimeError missing = failure(relay((CompletableFuture<Instant>) null).later(Duration.ZERO));
        check(missing.getStatus() == PolyGlueStatus.ProviderFailed && "The implementation returned no future".equals(missing.getMessage()), "A Java implementation that returns no future says so");

        Clock released = relay(running);
        PolyGlue.release(released);
        check(failure(released.later(Duration.ZERO)).getStatus() == PolyGlueStatus.StaleHandle, "A call through a released reference fails its future");

        // The first element already gave its owner token away when the second one refuses to cross.
        Label label = text -> text;
        PolyGlueRuntimeError incomplete = failure(relay(new OddClock(running, Arrays.asList(label, null))).lineup(List.of()));
        check(incomplete.getStatus() == PolyGlueStatus.InvalidDescriptor, "A list with a missing label fails the call, not " + incomplete);
        ServiceRegistry.set(Usher.class, given -> new Row(List.of(new Seat(message -> 1, "first"), new Seat(message -> 1, "\ud800")), null));
        PolyGlueRuntimeError torn = refusal(() -> ServiceRegistry.get(Usher.class).seat(new Row(List.of(), null)));
        ServiceRegistry.clear(Usher.class);
        ServiceRegistry.clear(Clock.class);
        check(torn.getStatus() == PolyGlueStatus.InvalidDescriptor, "A seat whose name is not text fails the call, not " + torn);
        await(() -> settled().entrySet().stream().allMatch(count -> count.getValue() <= before.get(count.getKey())), "A call that was cancelled, failed or never started leaves nothing behind");
    }

    // The Java clock answers on another thread while this one cancels, so each of the two wins some rounds.
    private static void verifyRace() {
        Clock racing = relay(new JavaClock());

        for (int round = 0; round < 2000; ++round) {
            CompletableFuture<Instant> raced = racing.later(Duration.ZERO);
            boolean cancelled = raced.cancel(true);
            check(raced.isDone() && raced.isCancelled() == cancelled, "A call ends once, by its cancellation or its answer");
        }
    }

    // Counts the native objects once the collector released what nothing uses any more, such as the proxies of the clocks. An owner token that nobody took over stays alive whatever it frees.
    private static Map<String, Long> settled() {
        for (int round = 0; round < 5; ++round) {
            System.gc();
            pause(20);
        }

        return Checks.alive();
    }

    private static void pause(long milliseconds) {
        try {
            Thread.sleep(milliseconds);
        } catch (InterruptedException error) {
            throw new IllegalStateException("The check was interrupted", error);
        }
    }

    private static Clock relay(CompletableFuture<Instant> later) {
        return relay(new OddClock(later, List.of()));
    }

    // Checks.relay would give Java its own object back, so the reference comes from the service slot.
    private static Clock relay(Clock clock) {
        ServiceRegistry.set(Clock.class, clock);
        return ServiceRegistry.get(Clock.class);
    }

    private static PolyGlueRuntimeError failure(Future<?> call) throws InterruptedException, TimeoutException {
        try {
            call.get(5, TimeUnit.SECONDS);
        } catch (ExecutionException error) {
            return (PolyGlueRuntimeError) error.getCause();
        }

        throw new IllegalStateException("The call must fail");
    }

    private static PolyGlueRuntimeError refusal(Runnable call) {
        try {
            call.run();
        } catch (PolyGlueRuntimeError error) {
            return error;
        }

        throw new IllegalStateException("The call must fail");
    }

    private static void await(BooleanSupplier condition, String message) {
        long deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(10);

        while (!condition.getAsBoolean()) {
            check(System.nanoTime() < deadline, message);
            pause(5);
        }
    }

    private static void check(boolean condition, String message) {
        if (!condition) {
            throw new IllegalStateException(message);
        }
    }
}
