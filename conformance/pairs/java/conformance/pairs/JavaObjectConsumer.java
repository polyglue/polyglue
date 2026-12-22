package conformance.pairs;

import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;
import polyglue.support.PolyGlueStatus;

/** Exchanges objects and callbacks with a partner from Java and records each passed case. */
final class JavaObjectConsumer {
    private final ObjectPartner partner;
    private final JavaRecorder recorder;

    JavaObjectConsumer(ObjectPartner partner, String provider) {
        this.partner = partner;
        recorder = new JavaRecorder(provider);
    }

    void verify() {
        verifyOwnObjects();
        verifyCreatedObjects();
        verifyInheritance();
        verifyCallbacks();
    }

    // The caller implements these counters and the partner uses them.
    private void verifyOwnObjects() {
        JavaCounter own = new JavaCounter("till", 5);
        JavaCounter other = new JavaCounter("door", 50);
        requireInput(partner.useCounter(own, 2).equals("till:7"), "both-directions");
        requireInput(own.total() == 7 && other.total() == 50, "identity");
        requireRoundTrip(partner.echoCounter(own).add(3) == 10 && own.total() == 10 && other.total() == 50, "identity");
    }

    // The partner implements these counters and the caller uses them.
    private void verifyCreatedObjects() {
        Counter first = partner.createCounter("one", 1);
        Counter second = partner.createCounter("two", 100);
        requireInput(first.label().equals("one") && second.label().equals("two"), "factory");
        requireInput(first.add(1) == 2 && second.add(1) == 101 && first.add(1) == 3, "multiple-objects");
        requireRoundTrip(partner.echoCounter(first).add(1) == 4 && first.add(1) == 5, "factory");
        requireRoundTrip(partner.echoCounter(second).add(1) == 102 && first.add(1) == 6, "multiple-objects");
        requireRoundTrip(partner.useCounter(first, 4).equals("one:10") && first.add(1) == 11, "both-directions");
    }

    // A derived counter returns as its base, and a cast finds the derived interface again.
    private void verifyInheritance() {
        JavaNamedCounter own = new JavaNamedCounter("desk", "Ana");
        requireInput(partner.useNamed(own, 4).equals("desk:Ana:4") && own.add(1) == 5, "inheritance");
        NamedCounter created = partner.createNamed("safe", "Bia");
        Counter echoed = partner.echoNamed(created);
        NamedCounter named = NamedCounter.cast(echoed);
        NamedCounter plain = NamedCounter.cast(partner.createCounter("one", 1));
        requireRoundTrip(echoed.add(6) == 6 && created.add(1) == 7 && named != null && named.owner().equals("Bia") && plain == null, "inheritance");
    }

    private void verifyCallbacks() {
        AtomicInteger calls = new AtomicInteger();
        AtomicReference<Thread> thread = new AtomicReference<>();
        Step step = value -> {
            calls.incrementAndGet();
            thread.set(Thread.currentThread());
            return value + 10;
        };
        requireCallback(partner.callScoped(step) == 36 && calls.get() == 3 && partner.refusesLateStep() && calls.get() == 3, "scoped");
        partner.keep(step);
        boolean kept = partner.callKept(7) == 17 && calls.get() == 4;
        partner.forget();
        requireCallback(kept && JavaRecorder.failure(() -> partner.callKept(7)) != PolyGlueStatus.Ok && calls.get() == 4, "retained");
        requireCallback(partner.callOnce(step, 1) && calls.get() == 5, "one-shot");
        requireCallback(partner.callFromThread(step, 8) == 18 && calls.get() == 6 && thread.get() != Thread.currentThread(), "thread-affinity");
        Step created = partner.createStep(20);
        requireCallback(created.invoke(2) == 22 && partner.callScoped(created) == 66, "return-values");
    }

    private void requireInput(boolean condition, String name) {
        recorder.require(condition, "interfaces.interface." + name, "input-output");
    }

    private void requireRoundTrip(boolean condition, String name) {
        recorder.require(condition, "interfaces.interface." + name, "round-trip");
    }

    private void requireCallback(boolean condition, String name) {
        recorder.require(condition, "callbacks.callback." + name, "callback-and-stream");
    }
}
