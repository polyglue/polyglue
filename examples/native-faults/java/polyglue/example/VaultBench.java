package polyglue.example;

import polyglue.support.PolyGlue;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;
import polyglue.support.ServiceRegistry;
import sample.vault.Audit;
import sample.vault.Entry;
import sample.vault.Kind;
import sample.vault.Vault;

// Records the latency of calls from Java into the C++ vault through the generated JNI bridge, and of a C++ call back into Java, as evidence without a threshold.
public final class VaultBench {
    private static final int WARMUP = 20000;
    private static final int SAMPLES = 5000;

    private VaultBench() {}

    public static void main(String[] arguments) throws IOException {
        if (arguments.length != 1) {
            throw new IllegalArgumentException("The benchmark needs an output path");
        }

        System.loadLibrary("strongbox");
        nativeInstall();
        Vault vault = ServiceRegistry.get(Vault.class);
        Entry entry = new Entry("rent", 1200, Kind.WITHDRAWAL, new byte[] {0, (byte) 255, (byte) 128}, List.of("home", "monthly"), "paid");
        Audit audit = audited -> audited.label();
        List<String> cases = new ArrayList<>();
        cases.add(measure("call with a scalar result", () -> vault.withdraw(40)));
        cases.add(measure("call with text and a list of text", () -> vault.labels("home ")));
        cases.add(measure("call with a record", () -> vault.store(entry)));
        cases.add(measure("call back into Java", () -> vault.review(audit)));
        cases.add(measure("service slot lookup and call", () -> {
            Vault looked = ServiceRegistry.get(Vault.class);
            looked.withdraw(40);
            PolyGlue.release(looked);
        }));
        cases.add(measure("take and release an interface reference", () -> PolyGlue.release(vault.branch("north"))));
        PolyGlue.release(vault);
        nativeClear();

        String runtime = System.getProperty("java.vm.name") + " " + System.getProperty("java.runtime.version");
        String platform = System.getProperty("os.name") + "-" + System.getProperty("os.arch");
        String report = String.format(Locale.ROOT, "{\"build\":\"release\",\"host\":\"java\",\"runtime\":\"%s\",\"platform\":\"%s\",\"samples\":%d,\"warmup\":%d,\"unit\":\"ns per operation\",\"cases\":[%s]}%n", runtime, platform, SAMPLES, WARMUP, String.join(",", cases));
        Files.writeString(Path.of(arguments[0]), report, StandardCharsets.UTF_8);
        System.out.printf("Generated Java bridge benchmark recorded %d cases%n", cases.size());
    }

    // Times one call at a time, so the median and tails describe a single crossing of the generated bridge. The JVM allocates through its own heap, so no allocation count is recorded.
    private static String measure(String name, Runnable call) {
        for (int index = 0; index < WARMUP; ++index) {
            call.run();
        }

        long[] durations = new long[SAMPLES];

        for (int index = 0; index < SAMPLES; ++index) {
            long start = System.nanoTime();
            call.run();
            durations[index] = System.nanoTime() - start;
        }

        Arrays.sort(durations);
        long median = durations[SAMPLES / 2];
        long p95 = durations[SAMPLES * 95 / 100];
        long p99 = durations[SAMPLES * 99 / 100];
        System.out.printf(Locale.ROOT, "%-36s median %8d  p95 %8d  p99 %8d%n", name, median, p95, p99);
        return String.format(Locale.ROOT, "{\"name\":\"%s\",\"median\":%d,\"p95\":%d,\"p99\":%d}", name, median, p95, p99);
    }

    private static native void nativeInstall();

    private static native void nativeClear();
}
