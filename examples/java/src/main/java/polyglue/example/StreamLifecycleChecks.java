package polyglue.example;

import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.Flow;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import polyglue.example.ledger.Breeder;
import polyglue.example.ledger.Checks;
import polyglue.example.ledger.Kennel;
import polyglue.example.ledger.Walk;
import polyglue.support.PolyGlueErrorDetails;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import polyglue.support.ServiceRegistry;

// Ends the streams of Java publishers and subscribers in every order: while a publisher waits, while it holds a lock, before it starts and without demand. A breeder read through its service slot crosses native code twice, so Java plays the producer and the reader of one stream.
final class StreamLifecycleChecks {
    private StreamLifecycleChecks() {}

    static void verify() throws InterruptedException, TimeoutException {
        long streams = Checks.alive().get("streams");
        Collector<String> locked = new Collector<>(Integer.MAX_VALUE);
        CompletableFuture.runAsync(() -> names(new LockingPublisher()).subscribe(locked));
        check(locked.await().completed() && locked.items().equals(List.of("only")), "A publisher that signals under its own lock never blocks the thread that asks for items");

        IdlePublisher idle = new IdlePublisher();
        OpenSubscriber<String> leaving = new OpenSubscriber<>(1);
        names(idle).subscribe(leaving);
        check(idle.cancelled().getCount() == 1, "A publisher with nothing to offer keeps its subscriber while the reader waits");
        leaving.cancel();
        check(idle.cancelled().await(5, TimeUnit.SECONDS), "Cancelling a stream cancels a publisher that has nothing to offer");

        Kennel kennel = Kennel.create();
        DemandSubscriber<Walk> exact = new DemandSubscriber<>(List.of(3L));
        kennel.walks(3).subscribe(exact);
        check(exact.await().completed() && exact.items().size() == 3, "A subscriber that asked for exactly the items of a stream learns that it completed");
        DemandSubscriber<Walk> nothing = new DemandSubscriber<>(List.of());
        kennel.walks(0).subscribe(nothing);
        check(nothing.await().completed(), "An empty stream completes for a subscriber that asked for nothing");

        ServiceRegistry.set(Breeder.class, new OddBreeder(subscriber -> {
            throw new IllegalStateException("The breeder takes no readers");
        }));
        PolyGlueRuntimeError refused = refusal(() -> ServiceRegistry.get(Breeder.class).names());
        check(refused.getStatus() == PolyGlueStatus.ProviderFailed && "The breeder takes no readers".equals(refused.getMessage()), "A publisher that throws instead of accepting its subscriber fails the call");
        ServiceRegistry.clear(Breeder.class);

        Collector<String> broken = new Collector<>(Integer.MAX_VALUE);
        names(new CountingPublisher<>(1, index -> "\ud800", null)).subscribe(broken);
        check(broken.await().failure() instanceof PolyGlueRuntimeError failure && failure.getStatus() == PolyGlueStatus.InvalidDescriptor && failure.getMessage().contains("surrogate pair"), "An item Java cannot send fails the stream with the reason");

        // These statuses describe a wait and never the end of a stream, so the reader learns that the publisher failed, and why.
        for (PolyGlueStatus waiting : List.of(PolyGlueStatus.DrainPending, PolyGlueStatus.NotReady)) {
            Collector<String> closing = new Collector<>(Integer.MAX_VALUE);
            names(new CountingPublisher<>(0, index -> "", new PolyGlueRuntimeError(waiting, new PolyGlueErrorDetails("ledger.Vault.close", "runtime", "The vault is still closing")))).subscribe(closing);
            check(closing.await().failure() instanceof PolyGlueRuntimeError failure && failure.getStatus() == PolyGlueStatus.ProviderFailed && failure.getDetails() != null && failure.getDetails().getMessage().equals("The vault is still closing"), "A publisher that fails with a wait status keeps its message");
        }

        awaitStreams(streams, "Every stream that ended, failed or never started leaves no native stream behind");
    }

    private static Flow.Publisher<String> names(Flow.Publisher<String> names) {
        ServiceRegistry.set(Breeder.class, new OddBreeder(names));
        Flow.Publisher<String> read = ServiceRegistry.get(Breeder.class).names();
        ServiceRegistry.clear(Breeder.class);
        return read;
    }

    // A reader learns the end of a stream a moment before the thread that ended it releases the producer.
    private static void awaitStreams(long expected, String message) throws InterruptedException {
        long deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(10);

        while (Checks.alive().get("streams") > expected) {
            check(System.nanoTime() < deadline, message);
            Thread.sleep(5);
        }
    }

    private static PolyGlueRuntimeError refusal(Runnable call) {
        try {
            call.run();
        } catch (PolyGlueRuntimeError failure) {
            return failure;
        }

        throw new IllegalStateException("The call must fail");
    }

    private static void check(boolean condition, String message) {
        if (!condition) {
            throw new IllegalStateException(message);
        }
    }
}
