package polyglue.example;

import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.Flow;
import polyglue.example.ledger.Crowd;
import polyglue.example.ledger.Darkroom;
import polyglue.example.ledger.Retoucher;
import polyglue.example.ledger.Sighting;
import polyglue.example.ledger.Snapshot;
import polyglue.support.PolyGlueData;
import polyglue.support.PolyGlueResult;
import polyglue.support.PolyGlueWeakRef;

// A Java retoucher. It reads and brightens the photos C++ lends it, keeps the shared photos it pins or frames and prints new shared photos.
final class JavaRetoucher implements Retoucher {
    // The view of the last measure call, which ends when that call returns.
    private PolyGlueData storedMeasured;
    private PolyGlueData storedPinned;
    private PolyGlueData storedFramed;
    private final List<PolyGlueData> storedKept = new ArrayList<>();
    private PolyGlueWeakRef<Darkroom> storedNoticed;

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

    // The shared photos C++ passed to gather and choose, which the retoucher keeps after the calls.
    List<PolyGlueData> kept() {
        return storedKept;
    }

    // The weak darkroom C++ passed to notice, which the retoucher keeps after the call without keeping the darkroom alive.
    PolyGlueWeakRef<Darkroom> noticed() {
        return storedNoticed;
    }

    @Override
    public PolyGlueWeakRef<Darkroom> notice(PolyGlueWeakRef<Darkroom> room) {
        storedNoticed = room;
        return room;
    }

    @Override
    public PolyGlueWeakRef<Darkroom> pickSighted(Sighting sighting) {
        return sighting.backup() != null ? sighting.backup() : sighting.target();
    }

    @Override
    public Sighting redirect(PolyGlueWeakRef<Darkroom> room, Sighting sighting) {
        return new Sighting(sighting.name() + " redirected", room, sighting.target());
    }

    @Override
    public List<PolyGlueWeakRef<Darkroom>> line(List<PolyGlueWeakRef<Darkroom>> rooms) {
        List<PolyGlueWeakRef<Darkroom>> reversed = new ArrayList<>(rooms);
        Collections.reverse(reversed);
        return reversed;
    }

    @Override
    public Map<String, PolyGlueWeakRef<Darkroom>> rooms(Map<String, PolyGlueWeakRef<Darkroom>> rooms) {
        Map<String, PolyGlueWeakRef<Darkroom>> kept = new HashMap<>();

        for (Map.Entry<String, PolyGlueWeakRef<Darkroom>> entry : rooms.entrySet()) {
            if ("aeiou".indexOf(entry.getKey().charAt(0)) >= 0) {
                kept.put(entry.getKey(), entry.getValue());
            }
        }

        return kept;
    }

    @Override
    public PolyGlueResult<PolyGlueWeakRef<Darkroom>, String> first(List<PolyGlueWeakRef<Darkroom>> rooms) {
        return rooms.isEmpty() ? PolyGlueResult.failure("nobody") : PolyGlueResult.success(rooms.get(0));
    }

    @Override
    public Crowd regroup(Crowd crowd) {
        return new Crowd(line(crowd.members()), crowd.rooms(), crowd.lead());
    }

    @Override
    public Flow.Publisher<PolyGlueWeakRef<Darkroom>> members(Crowd crowd) {
        return new CountingPublisher<>(crowd.members().size(), index -> crowd.members().get((int) index), null);
    }

    @Override
    public Flow.Publisher<Crowd> crowds(Crowd crowd) {
        return new CountingPublisher<>(1, index -> new Crowd(line(crowd.members()), crowd.rooms(), crowd.lead()), null);
    }

    // Answers on another thread with the crowd reversed and led by the given darkroom.
    @Override
    public CompletableFuture<Crowd> regroupLater(PolyGlueWeakRef<Darkroom> lead, Crowd crowd) {
        return CompletableFuture.supplyAsync(() -> new Crowd(line(crowd.members()), crowd.rooms(), PolyGlueResult.success(lead)));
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

    @Override
    public List<PolyGlueData> gather(List<PolyGlueData> photos, PolyGlueData extra) {
        storedKept.addAll(photos);
        List<PolyGlueData> gathered = new ArrayList<>();

        if (extra != null) {
            gathered.add(extra);
        }

        for (int index = photos.size() - 1; index >= 0; index--) {
            gathered.add(photos.get(index));
        }

        return gathered;
    }

    @Override
    public Map<String, PolyGlueData> shelve(Map<String, PolyGlueData> album) {
        if (album.containsKey("dusk")) {
            storedKept.add(album.get("dusk"));
        }

        Map<String, PolyGlueData> shelved = new HashMap<>();
        shelved.put("noon", PolyGlueData.copyOf(new byte[] {7}));

        if (album.containsKey("dawn")) {
            shelved.put("dawn", album.get("dawn"));
        }

        return shelved;
    }

    @Override
    public PolyGlueResult<PolyGlueData, String> choose(PolyGlueData photo) {
        storedKept.add(photo);
        byte[] bytes = photo.toByteArray();

        for (int index = 0; index < bytes.length; index++) {
            bytes[index] *= 2;
        }

        return PolyGlueResult.success(PolyGlueData.copyOf(bytes));
    }
}
