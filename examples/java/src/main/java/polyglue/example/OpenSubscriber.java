package polyglue.example;

import java.util.concurrent.Flow;

// Asks for a fixed number of items and leaves only when a check cancels it.
final class OpenSubscriber<T> implements Flow.Subscriber<T> {
    private final long storedDemand;
    private Flow.Subscription storedSubscription;

    OpenSubscriber(long demand) {
        storedDemand = demand;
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
    public void onNext(T item) {}

    @Override
    public void onError(Throwable failure) {}

    @Override
    public void onComplete() {}
}
