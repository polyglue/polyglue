package polyglue.example;

import java.math.BigInteger;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import sample.blocking.BlockingHttpClient;
import sample.blocking.BlockingReply;
import sample.blocking.NativeThread;

/** Calls the blocking client from an application-owned ExecutorService while the main thread keeps a heartbeat. The fixture delays its reply by 0.3 seconds, so the heartbeat proves the main thread never waited on the request. */
public final class BlockingCheck {
    private BlockingCheck() {}

    public static void main(String[] arguments) throws Exception {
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

        System.out.println("Java blocking worker passed");
    }
}
