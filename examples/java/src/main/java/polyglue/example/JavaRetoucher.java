package polyglue.example;

import polyglue.example.ledger.Retoucher;
import polyglue.example.ledger.Snapshot;
import polyglue.support.PolyGlueData;

// A Java retoucher. It reads and brightens the photos C++ lends it, keeps the shared photos it pins or frames and prints new shared photos.
final class JavaRetoucher implements Retoucher {
    // The view of the last measure call, which ends when that call returns.
    private PolyGlueData storedMeasured;
    private PolyGlueData storedPinned;
    private PolyGlueData storedFramed;

    PolyGlueData measured() {
        return storedMeasured;
    }

    PolyGlueData pinned() {
        return storedPinned;
    }

    // The shared photo of the last snapshot C++ passed to frame, which the retoucher keeps after the call.
    PolyGlueData framed() {
        return storedFramed;
    }

    @Override
    public long measure(PolyGlueData photo) {
        storedMeasured = photo;
        long sum = 0;

        for (byte value : photo.toByteArray()) {
            sum += value & 0xFF;
        }

        return sum;
    }

    @Override
    public void brighten(PolyGlueData photo) {
        byte[] bytes = photo.toByteArray();

        for (int index = 0; index < bytes.length; index++) {
            bytes[index] += 10;
        }

        photo.write(bytes);
    }

    @Override
    public void pin(PolyGlueData photo) {
        storedPinned = photo;
    }

    @Override
    public PolyGlueData print(int size) {
        byte[] bytes = new byte[size];

        for (int index = 0; index < size; index++) {
            bytes[index] = (byte) (7 + index);
        }

        PolyGlueData printed = PolyGlueData.allocate(size);
        printed.write(bytes);
        return printed;
    }

    @Override
    public Snapshot frame(Snapshot snapshot) {
        storedFramed = snapshot.photo();
        byte[] bytes = snapshot.photo().toByteArray();

        for (int index = 0; index < bytes.length; index++) {
            bytes[index] += 1;
        }

        return new Snapshot(snapshot.label() + " framed", PolyGlueData.copyOf(bytes));
    }
}
