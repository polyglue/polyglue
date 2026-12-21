package polyglue.example;

import java.util.List;
import java.util.concurrent.Flow;
import polyglue.example.ledger.Breeder;
import polyglue.example.ledger.Snapshot;
import polyglue.example.ledger.Visitor;
import polyglue.example.ledger.Walk;
import polyglue.support.PolyGlueData;
import polyglue.support.PolyGlueErrorDetails;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;

// Returns Java publishers that C++ reads as streams.
public final class JavaBreeder implements Breeder {
    private volatile List<PolyGlueData> streamedPhotos = List.of();
    private final CountingPublisher<Long> storedEndless = new CountingPublisher<>(Long.MAX_VALUE, index -> index + 1, null);

    // Whether C++ cancelled the endless publisher.
    boolean stopped() {
        return storedEndless.cancelled();
    }

    @Override
    public Flow.Publisher<Walk> litter(int count) {
        return new CountingPublisher<>(count, index -> new Walk("pup " + index, (int) index, List.of(), null), null);
    }

    @Override
    public Flow.Publisher<String> names() {
        List<String> names = List.of("Rex", "", "\u00c9t\u00e9");
        return new CountingPublisher<>(names.size(), index -> names.get((int) index), null);
    }

    @Override
    public Flow.Publisher<Integer> failing() {
        return new CountingPublisher<>(1, index -> 1, new PolyGlueRuntimeError(PolyGlueStatus.InvalidState, new PolyGlueErrorDetails("", "", "The breeder tripped")));
    }

    @Override
    public Flow.Publisher<Long> endless() {
        return storedEndless;
    }

    @Override
    public Flow.Publisher<Visitor> visitors() {
        List<Visitor> visitors = List.of(new JavaGuest("ann"), new JavaGuest("bo"));
        return new CountingPublisher<>(visitors.size(), index -> visitors.get((int) index), null);
    }

    // Streams snapshots and keeps their photos, so the checks can write each one once C++ dropped every item.
    @Override
    public Flow.Publisher<Snapshot> snapshots() {
        List<Snapshot> snapshots = List.of(new Snapshot("a", PolyGlueData.copyOf(new byte[] {1, 2})), new Snapshot("b", PolyGlueData.copyOf(new byte[] {3, 4, 5})));
        streamedPhotos = snapshots.stream().map(Snapshot::photo).toList();
        return new CountingPublisher<>(snapshots.size(), index -> snapshots.get((int) index), null);
    }

    // The photos the last snapshots publisher streamed.
    List<PolyGlueData> streamedPhotos() {
        return streamedPhotos;
    }

    @Override
    public Flow.Publisher<PolyGlueData> photos() {
        List<PolyGlueData> photos = List.of(PolyGlueData.copyOf(new byte[] {1, 2}), PolyGlueData.copyOf(new byte[] {3, 4, 5}));
        return new CountingPublisher<>(photos.size(), index -> photos.get((int) index), null);
    }
}
