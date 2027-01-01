package polyglue.example;

import java.io.InputStream;
import java.math.BigInteger;
import java.net.URI;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.concurrent.atomic.AtomicInteger;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import polyglue.support.ServiceRegistry;
import sample.blocking.BlockingHttpClient;
import sample.blocking.BlockingReply;
import sample.blocking.NativeThread;

/** Calls the blocking client from an application-owned ExecutorService while the main thread keeps a heartbeat. The fixture delays its reply by 0.3 seconds, so the heartbeat proves the main thread never waited on the request. */
public final class BlockingCheck {
    private BlockingCheck() {}

    public static void main(String[] arguments) throws Exception {
        System.loadLibrary("samples");
        String url = "http://127.0.0.1:" + arguments[0] + "/delay";
        BlockingHttpClient client = BlockingHttpClient.create();
        BigInteger mainThread = NativeThread.current();
        ExecutorService worker = Executors.newSingleThreadExecutor();

        Future<WorkerOutcome> outcome = worker.submit(() -> {
            BigInteger before = NativeThread.current();
            BlockingReply reply = client.requestBlocking(url);
            return new WorkerOutcome(before, NativeThread.current(), reply);
        });

        int heartbeats = 0;

        while (!outcome.isDone()) {
            heartbeats += 1;
            Thread.sleep(10);
        }

        WorkerOutcome result = outcome.get();
        worker.shutdown();
        BlockingReply reply = result.reply();
        boolean sameThread = reply.thread().equals(result.before()) && result.after().equals(result.before()) && !result.before().equals(mainThread);
        boolean late = Arrays.equals(reply.body(), "late".getBytes(StandardCharsets.UTF_8));

        if (reply.status() != 200 || !late || !sameThread || heartbeats < 3) {
            throw new AssertionError("Java blocking worker failed: " + result + ", " + heartbeats + " heartbeats");
        }

        try {
            client.requestBlocking("http://127.0.0.1:1/delay");
            throw new AssertionError("Java blocking worker failed: a refused connection returned");
        } catch (PolyGlueRuntimeError error) {
            if (error.getStatus() != PolyGlueStatus.ProviderFailed || !"The connection was refused".equals(error.getDetails().getMessage())) {
                throw new AssertionError("Java blocking worker failed: " + error.getMessage(), error);
            }
        }

        verifyClose(client, "http://127.0.0.1:" + arguments[0]);
        System.out.println("Java blocking worker passed");
    }

    // Java closes while C++ is blocked inside a call that holds a lambda. The close waits, the late lambda never runs, and the blocked call returns with the failure.
    private static void verifyClose(BlockingHttpClient client, String server) throws Exception {
        AtomicInteger reports = new AtomicInteger();
        ExecutorService worker = Executors.newSingleThreadExecutor();
        Future<PolyGlueStatus> outcome = worker.submit(() -> status(() -> client.requestReporting(server + "/hold", status -> reports.incrementAndGet() > 0)));

        client.requestBlocking(server + "/held");
        PolyGlueStatus closing = status(() -> ServiceRegistry.close(50));
        // A closing Java starts no call, so the JVM itself releases the held request.
        PolyGlueStatus refused = status(() -> client.requestBlocking(server + "/release"));

        try (InputStream released = URI.create(server + "/release").toURL().openStream()) {
            released.readAllBytes();
        }

        PolyGlueStatus blocked = outcome.get();
        worker.shutdown();
        PolyGlueStatus closed = status(() -> ServiceRegistry.close(5000));

        if (closing != PolyGlueStatus.DrainPending || refused != PolyGlueStatus.ClosedAttachment || blocked != PolyGlueStatus.ClosedAttachment || closed != PolyGlueStatus.Ok || reports.get() != 0) {
            throw new AssertionError("Java close during a blocked call failed: " + closing + ", " + refused + ", " + blocked + ", " + closed + ", " + reports);
        }

        // The next client attaches Java again. It closes Java from inside its own call, which ends at the time limit instead of waiting for itself.
        boolean pending = BlockingHttpClient.create().requestReporting(server + "/hello", reply -> reply == 200 && status(() -> ServiceRegistry.close(50)) == PolyGlueStatus.DrainPending);

        if (!pending || status(() -> ServiceRegistry.close(5000)) != PolyGlueStatus.Ok) {
            throw new AssertionError("Java close inside a callback failed: " + pending);
        }
    }

    private static PolyGlueStatus status(Runnable action) {
        try {
            action.run();
            return PolyGlueStatus.Ok;
        } catch (PolyGlueRuntimeError error) {
            return error.getStatus();
        }
    }
}
