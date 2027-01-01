package polyglue.support;

import java.util.concurrent.Flow;

/** Connects the publishers of Java with native streams. Native code calls these methods. */
final class Publishers {
    private Publishers() {}

    static Flow.Publisher<?> read(NativeStream stream) {
        return new StreamPublisher(stream);
    }

    static void write(Flow.Publisher<?> items, StreamSink sink) {
        StreamSubscriber subscriber = new StreamSubscriber(sink);
        sink.onCancel(subscriber::leave);
        items.subscribe(subscriber);
    }
}
