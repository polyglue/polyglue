package conformance.pairs;

import java.util.concurrent.BlockingQueue;
import java.util.concurrent.Flow;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;

/** Reads the numbers of a stream one by one, with the requests that its caller makes. */
final class JavaReader implements Flow.Subscriber<Integer> {
    static final Object END = "end";

    private final BlockingQueue<Object> events = new LinkedBlockingQueue<>();
    private volatile Flow.Subscription subscription;

    JavaReader(Flow.Publisher<Integer> publisher) {
        publisher.subscribe(this);
    }

    void request(long count) {
        subscription.request(count);
    }

    void cancel() {
        subscription.cancel();
    }

    /** Waits up to ten seconds for the next number, END or the error that ended the stream. */
    Object next() {
        try {
            return events.poll(10, TimeUnit.SECONDS);
        } catch (InterruptedException error) {
            throw new IllegalStateException(error);
        }
    }

    boolean reads(int first, int end) {
        for (int number = first; number < end; ++number) {
            if (!Integer.valueOf(number).equals(next())) {
                return false;
            }
        }

        return true;
    }

    @Override
    public void onSubscribe(Flow.Subscription value) {
        subscription = value;
    }

    @Override
    public void onNext(Integer item) {
        events.add(item);
    }

    @Override
    public void onError(Throwable error) {
        events.add(error);
    }

    @Override
    public void onComplete() {
        events.add(END);
    }
}
