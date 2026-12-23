package polyglue.example;

import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Flow;

// Guards its signals and its requests with one lock, as many publishers do. The second request arrives on the thread that took the first item, and only then another thread completes the stream under the lock, so a subscriber that holds a lock of its own while it requests would block both threads for ever.
final class LockingPublisher implements Flow.Publisher<String> {
    private final Object storedLock = new Object();
    private Flow.Subscriber<? super String> storedSubscriber;
    private int storedRequests;

    @Override
    public void subscribe(Flow.Subscriber<? super String> subscriber) {
        storedSubscriber = subscriber;
        subscriber.onSubscribe(new Requests());
    }

    private final class Requests implements Flow.Subscription {
        @Override
        public void request(long count) {
            storedRequests++;

            if (storedRequests == 1) {
                storedSubscriber.onNext("only");
                return;
            }

            completeUnderLock();

            synchronized (storedLock) {
                storedRequests++;
            }
        }

        @Override
        public void cancel() {}
    }

    // Returns once the other thread holds the lock.
    private void completeUnderLock() {
        CountDownLatch locked = new CountDownLatch(1);
        Thread completing = new Thread(() -> {
            synchronized (storedLock) {
                locked.countDown();
                storedSubscriber.onComplete();
            }
        });
        completing.setDaemon(true);
        completing.start();

        try {
            locked.await();
        } catch (InterruptedException error) {
            throw new IllegalStateException(error);
        }
    }
}
