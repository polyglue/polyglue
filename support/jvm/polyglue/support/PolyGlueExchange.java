package polyglue.support;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** Says how interface references cross one call. A caller lends its arguments and adopts its results, and an implementation retains its arguments and transfers its result. */
public final class PolyGlueExchange {
    /** Decodes a value whose owner tokens the exchange already holds. */
    @FunctionalInterface
    public interface Decoding<T> {
        T decode();
    }

    /** Finds the owner tokens in the words and byte slots of one element of a packed list. */
    @FunctionalInterface
    public interface Element {
        void expect(long[] words, byte[][] bytes);
    }

    private final boolean storedImplementation;
    private final List<PolyGlueProvider> storedLent = new ArrayList<>();
    private final List<Object> storedHeld = new ArrayList<>();
    private final TokenScope storedTokens = new TokenScope();

    private PolyGlueExchange(boolean implementation) {
        storedImplementation = implementation;
    }

    public static PolyGlueExchange caller() {
        return new PolyGlueExchange(false);
    }

    public static PolyGlueExchange implementation() {
        return new PolyGlueExchange(true);
    }

    public boolean isImplementation() {
        return storedImplementation;
    }

    /** The providers bound for the call, which the exchange releases once the call has returned. */
    public List<PolyGlueProvider> lent() {
        return storedLent;
    }

    /** The references, tokens and buffers a caller lends from its arguments. Holding them keeps their owner words reachable until the call returns, so the collector cannot release them during the call. */
    public List<Object> held() {
        return storedHeld;
    }

    /** Encodes the result of an implementation. Native code takes the owner tokens it transfers only with the whole value, so an encoding that fails releases those it already made. */
    public void encode(Runnable encoding) {
        boolean encoded = false;

        try {
            encoding.run();
            encoded = true;
        } finally {
            if (encoded) {
                storedTokens.clear();
            } else {
                storedTokens.release();
            }
        }
    }

    /** Decodes a result that holds owner tokens. The exchange first takes every token native code transferred, before a converter or a check of the application can fail, and releases those no decoded reference took over. */
    public <T> T adopt(Runnable expect, Decoding<T> decoding) {
        try {
            expect.run();
            return decoding.decode();
        } finally {
            storedTokens.release();
        }
    }

    /** Expects the owner token of an interface reference or callback at an offset. */
    public void expectProvider(long[] words, int offset) {
        track(Arrays.copyOfRange(words, offset, offset + 4), PolyGlueProvider::releaseToken);
    }

    /** Expects the owner token of shared bytes at an offset. */
    public void expectData(long[] words, int offset) {
        track(Arrays.copyOfRange(words, offset, offset + 4), PolyGlueData::releaseToken);
    }

    /** Expects a weak ticket at an offset. An empty ticket names no implementation and has nothing to release. */
    public void expectWeak(long[] words, int offset) {
        long[] weak = Arrays.copyOfRange(words, offset, offset + 4);

        if (!PolyGlueWeakRef.empty(weak)) {
            track(weak, PolyGlueWeakRef::releaseToken);
        }
    }

    /** Expects the owner tokens of every element of the packed list in a byte slot. */
    public void expectElements(byte[][] references, int offset, int width, int[] slots, Element element) {
        RecordListReader reader = new RecordListReader(Values.slot(references, offset), width, slots);

        for (int index = 0; index < reader.count(); ++index) {
            element.expect(reader.words(), reader.bytes());
        }
    }

    void track(long[] token, PolyGlueHandle.Release release) {
        storedTokens.track(token, release);
    }

    void claim(long[] words, int offset) {
        storedTokens.claim(words, offset);
    }

    public void release() {
        for (PolyGlueProvider provider : storedLent) {
            provider.release();
        }

        storedLent.clear();
        storedHeld.clear();
    }
}
