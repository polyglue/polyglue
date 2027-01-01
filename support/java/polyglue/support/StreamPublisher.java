package polyglue.support;

import java.util.Objects;
import java.util.concurrent.Flow;

/** Publishes a native stream. A stream has one reader, so a second subscriber receives a stale handle error. */
final class StreamPublisher implements Flow.Publisher<Object> {
    private final NativeStream storedStream;

    StreamPublisher(NativeStream stream) {
        storedStream = stream;
    }

    @Override
    public void subscribe(Flow.Subscriber<? super Object> subscriber) {
        Objects.requireNonNull(subscriber, "subscriber");

        try {
            storedStream.subscribe();
        } catch (PolyGlueRuntimeError error) {
            subscriber.onSubscribe(new RefusedSubscription());
            subscriber.onError(error);
            return;
        }

        StreamSubscription active = new StreamSubscription(storedStream, subscriber);
        subscriber.onSubscribe(active);
        // A stream can end before the subscriber asks for an item, so the subscription watches for the end from the start.
        active.drain();
    }
}
