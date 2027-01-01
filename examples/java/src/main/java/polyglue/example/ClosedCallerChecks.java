package polyglue.example;

import polyglue.support.PolyGlue;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.Flow;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import polyglue.example.ledger.Bank;
import polyglue.example.ledger.Darkroom;
import polyglue.example.ledger.Kennel;
import polyglue.example.ledger.Ledger;
import polyglue.example.ledger.Notifier;
import polyglue.example.ledger.Progress;
import polyglue.example.ledger.Walk;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import polyglue.support.PolyGlueWeakRef;
import polyglue.support.ServiceRegistry;

/** Closing Java ends every reference Java still holds, so none of them reaches C++ again, and a later use attaches Java again. */
final class ClosedCallerChecks {
    private ClosedCallerChecks() {}

    static void verify() throws InterruptedException, ExecutionException, TimeoutException {
        Ledger ledger = Ledger.create("closed");
        Bank bank = Bank.create();
        Kennel kennel = Kennel.create();
        Darkroom room = Darkroom.create();
        Notifier service = ServiceRegistry.get(Notifier.class);
        Progress pacing = bank.pacing(1).get(5, TimeUnit.SECONDS);
        PolyGlueWeakRef<Darkroom> weak = new PolyGlueWeakRef<>(room);
        Flow.Publisher<Walk> unread = kennel.walks(2);
        OpenSubscriber<Walk> reading = new OpenSubscriber<>(1);
        kennel.walks(2).subscribe(reading);
        reading.awaitItem();
        check(ledger.count() == 0L && pacing.invoke(1, 2) && weak.lock() != null && bank.total(1L, 2L).get(5, TimeUnit.SECONDS) == 3L, "Every reference works while Java is attached");

        ServiceRegistry.close(5000);
        check(status(ledger::count) == PolyGlueStatus.ClosedAttachment, "A proxy of a closed Java reaches no C++ object");
        check(status(() -> service.deliver("late")) == PolyGlueStatus.ClosedAttachment, "A service of a closed Java resolves no implementation");
        check(status(() -> pacing.invoke(1, 2)) == PolyGlueStatus.ClosedAttachment, "A callback of a closed Java reaches no C++ closure");
        check(status(weak::lock) == PolyGlueStatus.ClosedAttachment, "A weak reference of a closed Java locks nothing");
        check(status(() -> new PolyGlueWeakRef<>(room)) == PolyGlueStatus.ClosedAttachment, "A proxy of a closed Java gives no weak reference");
        check(failure(bank.total(1L, 2L)) == PolyGlueStatus.ClosedAttachment, "An async call of a closed Java never starts");
        Collector<Walk> late = new Collector<>(1);
        unread.subscribe(late);
        check(status(late.await().failure()) == PolyGlueStatus.ClosedAttachment, "A stream of a closed Java has no subscriber");
        reading.request(1);
        check(status(reading.awaitFailure()) == PolyGlueStatus.ClosedAttachment, "A subscription of a closed Java asks for no item");

        check(Ledger.create("again").count() == 0L, "A later use attaches Java again");
        check(status(ledger::count) == PolyGlueStatus.ClosedAttachment, "A later use never revives an earlier reference");
        PolyGlue.release(ledger);
        weak.release();
    }

    private static PolyGlueStatus status(Runnable call) {
        try {
            call.run();
            return PolyGlueStatus.Ok;
        } catch (PolyGlueRuntimeError error) {
            return error.getStatus();
        }
    }

    private static PolyGlueStatus status(Throwable failure) {
        return failure instanceof PolyGlueRuntimeError error ? error.getStatus() : PolyGlueStatus.Ok;
    }

    private static PolyGlueStatus failure(CompletableFuture<?> future) throws InterruptedException, TimeoutException {
        try {
            future.get(5, TimeUnit.SECONDS);
            return PolyGlueStatus.Ok;
        } catch (ExecutionException error) {
            return status(error.getCause());
        }
    }

    private static void check(boolean condition, String message) {
        if (!condition) {
            throw new IllegalStateException(message);
        }
    }
}
