package polyglue.example;

import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CopyOnWriteArrayList;
import java.util.concurrent.Executor;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;
import sample.subscriptions.LevelListener;

// Answers only after a pause, or refuses, and notes whether a level arrived while it was still busy with another.
final class SlowListener implements LevelListener {
    final List<Integer> levels = new CopyOnWriteArrayList<>();
    final AtomicBoolean overlapped = new AtomicBoolean();
    private final AtomicBoolean busy = new AtomicBoolean();
    private final boolean refuses;

    SlowListener(boolean refuses) {
        this.refuses = refuses;
    }

    @Override
    public CompletableFuture<Void> receive(int level) {
        if (busy.getAndSet(true)) {
            overlapped.set(true);
        }

        Executor later = CompletableFuture.delayedExecutor(2, TimeUnit.MILLISECONDS);

        return CompletableFuture.runAsync(() -> {
            levels.add(level);
            busy.set(false);

            if (refuses) {
                throw new IllegalStateException("The listener is full");
            }
        }, later);
    }
}
