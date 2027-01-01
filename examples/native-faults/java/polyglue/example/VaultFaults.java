package polyglue.example;

import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.concurrent.locks.LockSupport;
import java.util.function.Consumer;
import polyglue.support.PolyGlue;
import polyglue.support.PolyGlueResult;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import polyglue.support.ServiceRegistry;
import sample.vault.Entry;
import sample.vault.Kind;
import sample.vault.Office;
import sample.vault.Refusal;
import sample.vault.Vault;

// Fails every reference, object, array and text that JNI creates in each call in turn, from the Java proxy through the JNI bridge into the C++ vault and back into a Java callback. Each call must either return the exact result or fail with a typed error, and must leave no global root and no vault behind.
public final class VaultFaults {
    private static String currentScenario = "";
    private static long currentPoint = -1;

    private VaultFaults() {}

    private record Scenario(String name, Consumer<Vault> call) {}

    public static void main(String[] arguments) {
        System.loadLibrary("strongbox");
        require(nativeInstall(), "the JNI fault injector installs");
        Vault vault = ServiceRegistry.get(Vault.class);
        long points = 0;
        List<Scenario> all = scenarios();

        for (Scenario scenario : all) {
            long reached = sweep(vault, scenario);
            System.out.printf("%-26s %d injection points%n", scenario.name(), reached);
            points += reached;
        }

        currentScenario = "the whole sweep";
        require(points > 0, "an injection point");
        PolyGlue.release(vault);
        nativeClear();
        require(nativeGlobalReferences() == 0, "no global root after the sweep");
        System.out.printf("Generated Java bridge fault sweep passed: %d calls, %d injected failures%n", all.size(), points);
    }

    private static Entry entry() {
        return new Entry("rent", 1200, Kind.WITHDRAWAL, new byte[] {0, (byte) 255, (byte) 128}, List.of("home", "monthly"), "\u00e9 paid");
    }

    private static List<Scenario> scenarios() {
        return List.of(
                new Scenario("store a record", vault -> {
                    Entry stored = vault.store(entry());
                    require(stored.label().equals("main: rent"), "the stored label");
                    require(Arrays.equals(stored.receipt(), new byte[] {0, (byte) 255, (byte) 128}), "the stored receipt");
                    require(stored.tags().equals(List.of("home", "monthly", "kept")), "the stored tags");
                    require("\u00e9 paid".equals(stored.memo()), "the stored memo");
                }),
                new Scenario("list labels", vault -> require(vault.labels("home ").equals(List.of("home rent", "home food")), "the labels")),
                new Scenario("sum a list of records", vault -> {
                    Map<String, Long> sums = vault.totals(List.of(entry(), entry(), new Entry("food", 300, Kind.WITHDRAWAL, new byte[0], List.of(), null)));
                    require(sums.equals(Map.of("rent", 2400L, "food", 300L)), "the totals");
                }),
                new Scenario("find an optional record", vault -> {
                    Entry found = vault.find("rent");
                    require(found != null && "monthly".equals(found.memo()), "the found entry");
                    require(vault.find(null) == null, "the missing entry");
                }),
                new Scenario("return a business result", vault -> {
                    require(vault.withdraw(40).equals(new PolyGlueResult.Success<>(60L)), "the allowed withdrawal");
                    require(vault.withdraw(400).equals(new PolyGlueResult.Failure<>(Refusal.OVERDRAWN)), "the refused withdrawal");
                }),
                new Scenario("call back the caller", vault -> {
                    String audited = vault.review(audit -> "audited " + audit.label() + " " + audit.tags().size());
                    require(audited.equals("audited coffee 2"), "the audit line");
                }),
                new Scenario("return an interface", vault -> {
                    Vault branch = vault.branch("north");

                    try {
                        require(branch.labels("").equals(List.of("rent", "food")), "the branch labels");
                        require(branch.store(entry()).label().equals("main/north: rent"), "the branch label");
                    } finally {
                        PolyGlue.release(branch);
                    }
                }),
                new Scenario("return nested interfaces", vault -> {
                    Map<String, Office> offices = vault.offices(List.of("north", "south"));

                    try {
                        require(offices.size() == 2 && offices.get("north").name().equals("north"), "the offices");
                        require(offices.get("south").vaults().stream().map(kept -> kept.store(entry()).label()).toList().equals(List.of("main/south/front: rent", "main/south/back: rent")), "the vaults of an office");
                    } finally {
                        offices.values().forEach(office -> office.vaults().forEach(PolyGlue::release));
                    }
                }));
    }

    private static long sweep(Vault vault, Scenario scenario) {
        currentScenario = scenario.name();

        // A first call creates what the runtime keeps for the process, so the sweep starts from a settled baseline.
        currentPoint = -1;
        scenario.call().accept(vault);

        for (long point = 0; ; ++point) {
            currentPoint = point;
            long baseline = nativeGlobalReferences();
            long vaults = nativeVaults();
            boolean completed = false;
            nativeArm(point);

            try {
                scenario.call().accept(vault);
                completed = true;
            } catch (PolyGlueRuntimeError error) {
                require(error.getStatus() == PolyGlueStatus.ResourceExhausted || error.getStatus() == PolyGlueStatus.ProviderFailed, "the error status " + error.getStatus());
            } catch (OutOfMemoryError error) {
                throw new AssertionError(currentScenario + ": injection point " + point + " let the JVM allocation failure escape the generated bridge", error);
            }

            boolean fired = nativeDisarm();
            require(nativeGlobalReferences() == baseline, "the live global roots");
            require(settles(vaults), "the live vaults");

            if (!fired) {
                require(completed, "the call without an injected failure");
                return point;
            }
        }
    }

    // A call that failed half way leaves the references it already created to the collector.
    private static boolean settles(long vaults) {
        for (int round = 0; round < 200 && nativeVaults() != vaults; ++round) {
            System.gc();
            LockSupport.parkNanos(5_000_000);
        }

        return nativeVaults() == vaults;
    }

    private static void require(boolean condition, String what) {
        if (!condition) {
            throw new AssertionError(currentScenario + ": injection point " + currentPoint + " failed the check: " + what);
        }
    }

    private static native boolean nativeInstall();

    private static native void nativeArm(long point);

    private static native boolean nativeDisarm();

    private static native long nativeGlobalReferences();

    private static native long nativeVaults();

    private static native void nativeClear();
}
