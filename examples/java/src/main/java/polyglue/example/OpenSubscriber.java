package polyglue.example;

import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Flow;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

// Asks for a fixed number of items, then only for those a check requests, and leaves only when a check cancels it.
final class OpenSubscriber<T> implements Flow.Subscriber<T> {
    private final long storedDemand;
    private final CountDownLatch storedItem = new CountDownLatch(1);
    private final CountDownLatch storedFailed = new CountDownLatch(1);
    private volatile Throwable storedFailure;
    private Flow.Subscription storedSubscription;

    OpenSubscriber(long demand) {
        storedDemand = demand;
    }

    void request(long count) {
        storedSubscription.request(count);
    }

    /** Waits until the first item arrives. */
    void awaitItem() throws InterruptedException, TimeoutException {
        if (!storedItem.await(10, TimeUnit.SECONDS)) {
            throw new TimeoutException("The stream sent no item");
        }
    }

    /** Waits until the subscription fails, which the thread that delivers its signals reports. */
    Throwable awaitFailure() throws InterruptedException, TimeoutException {
        if (!storedFailed.await(10, TimeUnit.SECONDS)) {
            throw new TimeoutException("The subscription did not fail");
        }

        return storedFailure;
    }

    void cancel() {
        storedSubscription.cancel();
    }

    @Override
    public void onSubscribe(Flow.Subscription subscription) {
        storedSubscription = subscription;
        subscription.request(storedDemand);
    }

    @Override
    public void onNext(T item) {
        storedItem.countDown();
    }

    @Override
    public void onError(Throwable failure) {
        storedFailure = failure;
        storedFailed.countDown();
    }

    @Override
    public void onComplete() {}
}
