package conformance.pairs;

import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.atomic.AtomicReference;
import java.util.function.BooleanSupplier;
import polyglue.support.CancellationSource;
import polyglue.support.PolyGlueResult;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;

/** Awaits the operations and reads the streams of a partner from Java and records each passed case. */
final class JavaFlowConsumer {
    private final FlowPartner partner;
    private final JavaRecorder recorder;

    JavaFlowConsumer(FlowPartner partner, String provider) {
        this.partner = partner;
        recorder = new JavaRecorder(provider);
    }

    void verify() {
        verifyCategories();
        verifyThread();
        verifyCompletion();
        verifyCancellation();
        verifyEnds();
        verifyDemand();
    }

    private void verifyCategories() {
        ModelPartner rules = new JavaModelPartner();
        List<String> names = List.of("a", "b");
        BuyerPage page = new BuyerPage(List.of(new Buyer("a", Level.LOW)), 41);
        PolyGlueResult<String, Level> outcome = new PolyGlueResult.Success<>("fine");
        boolean values = partner.answerCount(5).join() == 6 && partner.answerNames(names).join().equals(rules.nextNames(names)) && partner.answerPage(page).join().equals(rules.nextPage(page));
        boolean wrapped = "found".equals(partner.answerNote(null).join()) && partner.answerNote("found").join() == null && partner.answerOutcome(outcome).join().equals(rules.nextOutcome(outcome));
        boolean references = partner.answerCounter("late").join().add(6) == 6 && partner.answerStep(30).join().invoke(3) == 33;
        boolean nothing = partner.answerNothing().join() == null;
        requireAsync(values && wrapped && references && nothing, "every-return-category");
    }

    private void verifyThread() {
        AtomicReference<Thread> thread = new AtomicReference<>();
        Step step = value -> {
            thread.set(Thread.currentThread());
            return value + 10;
        };
        boolean answered = partner.callFromThread(step, 8).join() == 18;
        recorder.require(answered && thread.get() != null && thread.get() != Thread.currentThread(), "callbacks.callback.thread-affinity", "callback-and-stream");
    }

    private void verifyCompletion() {
        requireAsync(partner.answerAtOnce(7).join() == 7, "inline-completion");
        CompletableFuture<Integer> delayed = partner.answerWhenOpen(8);
        pause(20);
        boolean early = delayed.isDone();
        partner.open();
        requireAsync(!early && delayed.join() == 8, "delayed-completion");
        requireAsync(JavaRecorder.failure(partner.fail()) == PolyGlueStatus.ProviderFailed, "error");
    }

    private void verifyCancellation() {
        CancellationSource first = new CancellationSource();
        CompletableFuture<Integer> call = partner.runEndlessly(first.token());
        boolean started = becomes(partner::isRunning);
        call.cancel(true);
        first.cancel();
        boolean cancelled = started && call.isCancelled() && becomes(() -> !partner.isRunning());
        CancellationSource second = new CancellationSource();
        CompletableFuture<Integer> endless = partner.runEndlessly(second.token());
        started = becomes(partner::isRunning);
        second.cancel();
        requireAsync(cancelled && started && JavaRecorder.failure(endless) == PolyGlueStatus.Cancelled && becomes(() -> !partner.isRunning()), "cancellation");
    }

    private void verifyEnds() {
        JavaReader numbers = new JavaReader(partner.streamNumbers(100));
        numbers.request(101);
        requireStream(numbers.reads(0, 100), "ordering");
        boolean ended = numbers.next() == JavaReader.END;
        JavaReader broken = new JavaReader(partner.streamAndFail());
        broken.request(3);
        int count = 0;
        Object event = broken.next();

        while (Integer.valueOf(count).equals(event)) {
            ++count;
            event = broken.next();
        }

        boolean failed = count <= 2 && event instanceof PolyGlueRuntimeError error && error.getStatus() == PolyGlueStatus.ProviderFailed;
        requireStream(ended && failed, "terminal-state");
    }

    private void verifyDemand() {
        JavaReader endless = new JavaReader(partner.streamEndlessly());
        endless.request(2);
        requireStream(staysClose(2) && endless.reads(0, 2), "backpressure");
        boolean slow = true;

        for (int number = 2; number < 6; ++number) {
            endless.request(1);
            slow = slow && endless.reads(number, number + 1) && staysClose(number + 1);
        }

        requireStream(slow, "slow-consumer");
        boolean streamed = partner.isStreaming();
        endless.cancel();
        requireStream(streamed && becomes(() -> !partner.isStreaming()), "cancellation");
    }

    // The partner can be at most two numbers ahead of the requests, whatever time the reader takes.
    private boolean staysClose(int requested) {
        pause(30);
        return partner.producedCount() <= requested + 2;
    }

    // Waits up to ten seconds until the condition holds.
    private static boolean becomes(BooleanSupplier condition) {
        for (int patience = 10_000; patience > 0; --patience) {
            if (condition.getAsBoolean()) {
                return true;
            }

            pause(1);
        }

        return false;
    }

    private static void pause(long milliseconds) {
        try {
            Thread.sleep(milliseconds);
        } catch (InterruptedException error) {
            throw new IllegalStateException(error);
        }
    }

    private void requireAsync(boolean condition, String name) {
        recorder.require(condition, "async.async." + name, "async");
    }

    private void requireStream(boolean condition, String name) {
        recorder.require(condition, "streams.stream." + name, "callback-and-stream");
    }
}
