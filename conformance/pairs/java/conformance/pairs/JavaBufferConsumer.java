package conformance.pairs;

import java.util.concurrent.CompletableFuture;
import polyglue.support.PolyGlueData;
import polyglue.support.PolyGlueStatus;

/** Lends and shares bytes with a partner from Java and records each passed case. */
final class JavaBufferConsumer {
    private final BufferPartner partner;
    private final JavaRecorder recorder;

    JavaBufferConsumer(BufferPartner partner, String provider) {
        this.partner = partner;
        recorder = new JavaRecorder(provider);
    }

    void verify() {
        verifyViews();
        verifyRetention();
        verifyCopies();
        verifyRelease();
    }

    private void verifyViews() {
        PolyGlueData data = JavaBytes.create(3, 100);
        requireBorrowed(partner.checksum(data) == 5250, "data-view.scoped-view");
        requireBorrowed(!partner.readsOldView(), "data-view.rejected-escape");
        partner.advance(data);
        boolean advanced = JavaBytes.are(data, 4, 100);
        PolyGlueData slice = data.slice(0, 4);
        boolean refused = JavaRecorder.failure(() -> partner.advance(data)) == PolyGlueStatus.InvalidState && JavaBytes.are(data, 4, 100);
        slice.release();
        partner.advance(data);
        requireBorrowed(advanced && refused && JavaBytes.are(data, 5, 100), "mutable-data-view.mutation-exclusivity");
    }

    private void verifyRetention() {
        PolyGlueData data = JavaBytes.create(3, 100);
        CompletableFuture<Long> sum = partner.sumWhenOpen(data);
        data.release();
        partner.open();
        requireOwned(sum.join() == 5250, "async-retention");
        PolyGlueData whole = JavaBytes.create(3, 100);
        partner.keepSlice(whole, 10, 20);
        whole.release();
        requireOwned(JavaBytes.are(partner.kept(), 13, 20), "retained-slice");
        partner.drop();
    }

    private void verifyCopies() {
        PolyGlueData data = JavaBytes.create(3, 100);
        long before = PolyGlueData.copyCount()[0];
        partner.keep(data);
        PolyGlueData returned = partner.kept();
        long shared = PolyGlueData.copyCount()[0];
        PolyGlueData copy = PolyGlueData.copyOf(JavaBytes.range(7, 3));
        long after = PolyGlueData.copyCount()[0];
        requireOwned(shared == before && after == before + 1 && JavaBytes.are(returned, 3, 100) && JavaBytes.are(copy, 7, 3), "copy-count");
        partner.drop();
    }

    private void verifyRelease() {
        PolyGlueData created = partner.create(40, 16);
        PolyGlueData data = JavaBytes.create(3, 100);
        partner.keep(data);
        PolyGlueStatus shared = JavaRecorder.failure(() -> data.write(JavaBytes.range(60, 100)));
        partner.drop();
        data.write(JavaBytes.range(60, 100));
        requireOwned(JavaBytes.are(created, 40, 16) && shared == PolyGlueStatus.InvalidState && JavaBytes.are(data, 60, 100), "owner-release");
        int before = Roster.freedCount();
        PolyGlueData tracked = Roster.trackedData();
        partner.keep(tracked);
        tracked.release();
        boolean held = Roster.freedCount() == before;
        partner.drop();
        requireOwned(held && Roster.freedCount() == before + 1, "teardown");
    }

    private void requireBorrowed(boolean condition, String name) {
        recorder.require(condition, "buffers." + name, "borrowed-data");
    }

    private void requireOwned(boolean condition, String name) {
        recorder.require(condition, "buffers.data-ref." + name, "owned-data");
    }
}
