package geo.sample;

import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.Flow;

/** Collects every value of a stream and completes when the stream ends or fails. */
final class StreamCollector<T> implements Flow.Subscriber<T> {
    private final List<T> storedValues = new ArrayList<>();
    private final CompletableFuture<List<T>> storedResult = new CompletableFuture<>();

    static <T> CompletableFuture<List<T>> collect(Flow.Publisher<T> values) {
        StreamCollector<T> collector = new StreamCollector<>();
        values.subscribe(collector);
        return collector.storedResult;
    }

    @Override
    public void onSubscribe(Flow.Subscription subscription) {
        subscription.request(Long.MAX_VALUE);
    }

    @Override
    public void onNext(T value) {
        storedValues.add(value);
    }

    @Override
    public void onError(Throwable failure) {
        storedResult.completeExceptionally(failure);
    }

    @Override
    public void onComplete() {
        storedResult.complete(storedValues);
    }
}
