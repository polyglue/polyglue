package polyglue.example;

import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Flow;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

/** Asks for the items of a stream in the given batches, and records whether an item ever arrived without demand. */
final class DemandSubscriber<T> implements Flow.Subscriber<T> {
    private final List<Long> storedBatches;
    private final List<T> storedItems = new ArrayList<>();
    private final CountDownLatch storedDone = new CountDownLatch(1);
    private Flow.Subscription storedSubscription;
    private Throwable storedFailure;
    private long storedOutstanding;
    private int storedBatch;
    private boolean storedOverran;
    private boolean storedCompleted;

    DemandSubscriber(List<Long> batches) {
        storedBatches = batches;
    }

    @Override
    public void onSubscribe(Flow.Subscription subscription) {
        storedSubscription = subscription;
        requestBatch();
    }

    @Override
    public void onNext(T item) {
        storedItems.add(item);
        storedOverran |= storedOutstanding == 0;
        storedOutstanding--;

        if (storedOutstanding == 0) {
            requestBatch();
        }
    }

    @Override
    public void onError(Throwable failure) {
        storedFailure = failure;
        storedDone.countDown();
    }

    @Override
    public void onComplete() {
        storedCompleted = true;
        storedDone.countDown();
    }

    // The demand is recorded before the request, because the request may deliver an item before it returns.
    private void requestBatch() {
        if (storedBatch < storedBatches.size()) {
            long count = storedBatches.get(storedBatch++);
            storedOutstanding = Math.max(count, 0);
            storedSubscription.request(count);
        }
    }

    /** Waits until the stream completes or fails. */
    DemandSubscriber<T> await() throws InterruptedException, TimeoutException {
        if (!storedDone.await(10, TimeUnit.SECONDS)) {
            throw new TimeoutException("The stream did not finish");
        }

        return this;
    }

    List<T> items() {
        return storedItems;
    }

    Throwable failure() {
        return storedFailure;
    }

    boolean overran() {
        return storedOverran;
    }

    boolean completed() {
        return storedCompleted;
    }
}
