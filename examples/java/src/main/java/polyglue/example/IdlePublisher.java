package polyglue.example;

import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Flow;

// Accepts its subscriber and never offers an item, like a sensor with nothing to report, and records when the subscriber cancels.
final class IdlePublisher implements Flow.Publisher<String> {
    private final CountDownLatch storedCancelled = new CountDownLatch(1);

    CountDownLatch cancelled() {
        return storedCancelled;
    }

    @Override
    public void subscribe(Flow.Subscriber<? super String> subscriber) {
        subscriber.onSubscribe(new Idle());
    }

    private final class Idle implements Flow.Subscription {
        @Override
        public void request(long count) {}

        @Override
        public void cancel() {
            storedCancelled.countDown();
        }
    }
}
