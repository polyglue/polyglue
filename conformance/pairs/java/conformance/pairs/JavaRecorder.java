package conformance.pairs;

import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;
import java.util.function.UnaryOperator;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;

/** Compares the answers of one partner and records each passed case. */
final class JavaRecorder {
    private final String provider;

    JavaRecorder(String provider) {
        this.provider = provider;
    }

    <T> void run(List<JavaCases.Case<T>> table, UnaryOperator<T> next, UnaryOperator<T> echo) {
        for (JavaCases.Case<T> item : table) {
            require(JavaCases.same(next.apply(item.value()), JavaCases.follow(table, item.value())), item.id(), "input-output");
            require(JavaCases.same(echo.apply(item.value()), item.value()), item.id(), "round-trip");
        }
    }

    static PolyGlueStatus failure(Runnable operation) {
        try {
            operation.run();
        } catch (PolyGlueRuntimeError error) {
            return error.getStatus();
        }

        return PolyGlueStatus.Ok;
    }

    /** The status of a future that failed, which join wraps in an exception of its own. */
    static PolyGlueStatus failure(CompletableFuture<?> answer) {
        try {
            answer.join();
        } catch (CompletionException error) {
            return error.getCause() instanceof PolyGlueRuntimeError cause ? cause.getStatus() : PolyGlueStatus.Ok;
        }

        return PolyGlueStatus.Ok;
    }

    void require(boolean condition, String id, String usage) {
        if (!condition) {
            throw new IllegalStateException(id + " " + usage + " java->" + provider + " returned another value");
        }

        // A value without a name is only checked, because its case has one more value after it.
        if (!id.isEmpty()) {
            Roster.passed(id, usage, "java", provider);
        }
    }
}
