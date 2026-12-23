package polyglue.support;

import java.util.ArrayDeque;
import java.util.Deque;
import java.util.Iterator;

/** Holds the owner tokens of one value while it crosses and nobody owns them yet, so a value that fails half way releases every one of them. */
final class TokenScope {
    private static final class Entry {
        private final long[] storedToken;
        private final PolyGlueHandle.Release storedRelease;

        private Entry(long[] token, PolyGlueHandle.Release release) {
            storedToken = token;
            storedRelease = release;
        }

        private boolean matches(long[] words, int offset) {
            return storedToken[0] == words[offset] && storedToken[1] == words[offset + 1] && storedToken[2] == words[offset + 2] && storedToken[3] == words[offset + 3];
        }
    }

    private final Deque<Entry> storedEntries = new ArrayDeque<>();

    void track(long[] token, PolyGlueHandle.Release release) {
        storedEntries.addLast(new Entry(token, release));
    }

    /** Forgets a token that got an owner. A value is decoded in the order its tokens were found, so the token is nearly always the first one. */
    void claim(long[] words, int offset) {
        Iterator<Entry> entries = storedEntries.iterator();

        while (entries.hasNext()) {
            if (entries.next().matches(words, offset)) {
                entries.remove();
                return;
            }
        }
    }

    void clear() {
        storedEntries.clear();
    }

    // The failure that ends the value is already on its way to the caller, so the status of a release is not reported.
    void release() {
        while (!storedEntries.isEmpty()) {
            Entry entry = storedEntries.removeFirst();
            entry.storedRelease.release(entry.storedToken);
        }
    }
}
