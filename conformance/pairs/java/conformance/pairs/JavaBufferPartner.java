package conformance.pairs;

import java.util.concurrent.CompletableFuture;
import polyglue.support.PolyGlueData;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;

/** The partner that Java implements for views and shared bytes. */
final class JavaBufferPartner implements BufferPartner {
    private PolyGlueData view;
    private PolyGlueData kept;
    private Runnable waiting;
    private int permits;

    @Override
    public long checksum(PolyGlueData data) {
        view = data;
        return JavaBytes.sum(data);
    }

    @Override
    public boolean readsOldView() {
        try {
            view.toByteArray();
            return true;
        } catch (PolyGlueRuntimeError error) {
            if (error.getStatus() != PolyGlueStatus.StaleHandle) {
                throw error;
            }
        }

        return false;
    }

    @Override
    public void advance(PolyGlueData data) {
        byte[] bytes = data.toByteArray();

        for (int index = 0; index < bytes.length; ++index) {
            ++bytes[index];
        }

        data.write(bytes);
    }

    @Override
    public void keep(PolyGlueData data) {
        drop();
        kept = data;
    }

    @Override
    public void keepSlice(PolyGlueData data, int offset, int length) {
        drop();
        kept = data.slice(offset, length);
        data.release();
    }

    @Override
    public PolyGlueData kept() {
        return kept;
    }

    @Override
    public void drop() {
        if (kept != null) {
            kept.release();
            kept = null;
        }
    }

    @Override
    public PolyGlueData create(int first, int size) {
        drop();
        kept = JavaBytes.create(first, size);
        return kept;
    }

    @Override
    public CompletableFuture<Long> sumWhenOpen(PolyGlueData data) {
        CompletableFuture<Long> answer = new CompletableFuture<>();
        Runnable sum = () -> {
            long total = JavaBytes.sum(data);
            data.release();
            answer.complete(total);
        };

        synchronized (this) {
            if (permits == 0) {
                waiting = sum;
                return answer;
            }

            --permits;
        }

        sum.run();
        return answer;
    }

    @Override
    public void open() {
        Runnable opened;

        synchronized (this) {
            opened = waiting;
            waiting = null;
            permits += opened == null ? 1 : 0;
        }

        if (opened != null) {
            opened.run();
        }
    }
}
