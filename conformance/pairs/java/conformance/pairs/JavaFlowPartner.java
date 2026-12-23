package conformance.pairs;

import java.util.List;
import java.util.concurrent.CancellationException;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.Flow;
import java.util.function.Supplier;
import polyglue.support.CancellationToken;
import polyglue.support.PolyGlueResult;

/** The partner that Java implements for async operations and streams. */
final class JavaFlowPartner implements FlowPartner {
    private final JavaModelPartner models = new JavaModelPartner();
    private Runnable waiting;
    private int permits;
    private volatile boolean running;
    private volatile JavaNumbers endlessNumbers = new JavaNumbers(0, null);

    @Override
    public CompletableFuture<Integer> answerCount(int value) {
        return later(() -> value + 1);
    }

    @Override
    public CompletableFuture<List<String>> answerNames(List<String> value) {
        return later(() -> models.nextNames(value));
    }

    @Override
    public CompletableFuture<BuyerPage> answerPage(BuyerPage value) {
        return later(() -> models.nextPage(value));
    }

    @Override
    public CompletableFuture<String> answerNote(String value) {
        return later(() -> models.nextNote(value));
    }

    @Override
    public CompletableFuture<PolyGlueResult<String, Level>> answerOutcome(PolyGlueResult<String, Level> value) {
        return later(() -> models.nextOutcome(value));
    }

    @Override
    public CompletableFuture<Counter> answerCounter(String label) {
        return later(() -> new JavaCounter(label, 0));
    }

    @Override
    public CompletableFuture<Step> answerStep(int amount) {
        return later(() -> value -> value + amount);
    }

    @Override
    public CompletableFuture<Void> answerNothing() {
        return later(() -> null);
    }

    @Override
    public CompletableFuture<Integer> callFromThread(Step step, int value) {
        return CompletableFuture.supplyAsync(() -> step.invoke(value), work -> new Thread(work).start());
    }

    @Override
    public CompletableFuture<Integer> answerAtOnce(int value) {
        return CompletableFuture.completedFuture(value);
    }

    @Override
    public CompletableFuture<Integer> answerWhenOpen(int value) {
        CompletableFuture<Integer> answer = new CompletableFuture<>();

        synchronized (this) {
            if (permits == 0) {
                waiting = () -> answer.complete(value);
                return answer;
            }

            --permits;
        }

        answer.complete(value);
        return answer;
    }

    @Override
    public void open() {
        Runnable opened;

        synchronized (this) {
            opened = waiting;
            waiting = null;
            permits += opened == null ? 1 : 0;
        }

        if (opened != null) {
            opened.run();
        }
    }

    @Override
    public CompletableFuture<Integer> fail() {
        return later(() -> {
            throw new IllegalStateException("The Java partner fails");
        });
    }

    @Override
    public CompletableFuture<Integer> runEndlessly(CancellationToken token) {
        // A call cancelled before the pool starts this work never runs it, so the work itself says when it runs.
        return later(() -> {
            running = true;

            while (!token.isCancelled()) {
                Thread.onSpinWait();
            }

            running = false;
            throw new CancellationException("The caller cancelled the token");
        });
    }

    @Override
    public boolean isRunning() {
        return running;
    }

    @Override
    public Flow.Publisher<Integer> streamNumbers(int count) {
        return new JavaNumbers(count, null);
    }

    @Override
    public Flow.Publisher<Integer> streamEndlessly() {
        endlessNumbers = new JavaNumbers(Integer.MAX_VALUE, null);
        return endlessNumbers;
    }

    @Override
    public boolean isStreaming() {
        return endlessNumbers.active();
    }

    @Override
    public int producedCount() {
        return endlessNumbers.produced();
    }

    @Override
    public Flow.Publisher<Integer> streamAndFail() {
        return new JavaNumbers(2, new IllegalStateException("The Java partner fails"));
    }

    private static <T> CompletableFuture<T> later(Supplier<T> work) {
        return CompletableFuture.supplyAsync(work);
    }
}
