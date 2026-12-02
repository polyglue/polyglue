package polyglue.example;

import java.math.BigInteger;
import java.time.Duration;
import java.time.Instant;
import java.time.LocalDate;
import java.util.Objects;
import java.util.UUID;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import polyglue.example.ledger.Access;
import polyglue.example.ledger.Bank;
import polyglue.example.ledger.Checks;
import polyglue.example.ledger.Clock;
import polyglue.example.ledger.Ledger;
import polyglue.example.ledger.Member;
import polyglue.example.ledger.Notifier;
import polyglue.example.ledger.Receipt;
import polyglue.example.ledger.Tier;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import polyglue.support.ServiceRegistry;

// Calls a C++ ledger from Java and lets C++ call Java implementations, with every value kind the Java bindings map.
public final class LedgerChecks {
    private static final Instant NOW = Instant.parse("2026-12-01T10:15:30.123456Z");

    private LedgerChecks() {}

    public static void main(String[] arguments) throws InterruptedException, ExecutionException, TimeoutException {
        System.load(Objects.requireNonNull(System.getProperty("polyglue.fixture"), "Set polyglue.fixture to the JNI library path"));

        try {
            verifyValues();
            verifyReferences();
            verifyRelease();
            verifyServices();
            verifyFactories();
        } finally {
            ServiceRegistry.drainDeferredReleases();
        }

        System.out.println("Java values, interfaces, statics, services and async passed");
    }

    private static void verifyValues() {
        Member member = member("Ana", (short) 255, Instant.parse("1969-12-31T23:59:59.999999Z"));

        Ledger ledger = Ledger.create("bank");
        Receipt receipt = ledger.save(member);
        check(receipt.member().equals(member) && "bank".equals(receipt.note()), "A record with every value kind round-trips exactly");
        check(receipt.total() == Long.MIN_VALUE + 4294967295L, "C++ reads the extreme signed and unsigned values");
        check(receipt.member().access().rawValue() == (1 | 0x80000000) && receipt.member().tier() == Tier.Frozen, "Flags keep bit 31 and a negative enum keeps its value");
        check(Double.doubleToRawLongBits(receipt.member().score()) == Double.doubleToRawLongBits(-0.0) && Float.isNaN(receipt.member().rating()), "Floats keep their bits");
        check(member.equals(ledger.find("Ana")) && ledger.find("Bob") == null && ledger.count() == 1L, "An optional record and an unsigned count come back");
        check(status(() -> ledger.save(member("Big", (short) 256, NOW))) == PolyGlueStatus.InvalidArgument, "An unsigned value outside its range is rejected");
        check(status(() -> ledger.save(member("Fine", (short) 1, NOW.plusNanos(1)))) == PolyGlueStatus.PrecisionLoss, "A timestamp finer than a microsecond is rejected");
        check(status(() -> ledger.save(member("\uD800", (short) 1, NOW))) == PolyGlueStatus.InvalidArgument, "Text with an unpaired surrogate is rejected");
    }

    private static void verifyReferences() {
        JavaNotifier notifier = new JavaNotifier();

        Ledger ledger = Ledger.create("bank");
        check(ledger.announce(notifier, "hi") == 8 && "bank: hi".equals(notifier.lastMessage()), "C++ calls a Java notifier passed as an argument");

        Notifier relayed = ledger.relay(notifier);
        check(relayed.deliver("x") == 1 && "x".equals(notifier.lastMessage()), "A Java notifier returned by C++ still reaches the Java object");
        check(Checks.verifyNotifier(new JavaNotifier()) == 1, "A static operation passes a Java notifier to C++");

        PolyGlueRuntimeError empty = error(() -> ledger.find(""));
        check(empty.status() == PolyGlueStatus.ProviderFailed && "ledger.Ledger.find".equals(empty.details().operation()) && "A member name is required".equals(empty.details().message()), "A C++ failure reaches Java with the operation and safe message it published");

        PolyGlueRuntimeError refused = error(() -> ledger.announce(new RefusingNotifier(), "hi"));
        check(refused.status() == PolyGlueStatus.ProviderFailed && "ledger.Notifier.deliver".equals(refused.details().operation()) && "The notifier refused".equals(refused.details().message()), "A Java failure crosses into C++ and comes back with its operation and message");
    }

    // The collector releases a ledger nothing refers to anymore, and release() releases one at once. The earlier checks dropped their ledgers, so the collector releases those first.
    private static void verifyRelease() throws InterruptedException {
        awaitAlive(0, "Collecting the ledgers of the earlier checks releases them");
        check(Ledger.create("temporary").count() == 0L && Ledger.alive() == 1, "A ledger nothing refers to stays alive until the collector finds it");
        awaitAlive(0, "Collecting the last Java reference releases the C++ ledger");

        Ledger ledger = Ledger.create("heavy");
        check(Ledger.alive() == 1, "A new ledger is alive");
        ledger.release();
        check(Ledger.alive() == 0, "release() releases the C++ ledger at once");
        ledger.release();
        check(status(ledger::count) == PolyGlueStatus.StaleHandle, "A call through a released reference fails with a stale handle");
    }

    // The collector runs when the JVM decides, so the check asks for it until the cleaner releases the ledger or the time runs out.
    private static void awaitAlive(int expected, String message) throws InterruptedException {
        long deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(10);

        while (Ledger.alive() != expected) {
            check(System.nanoTime() < deadline, message);
            System.gc();
            Thread.sleep(10);
        }
    }

    private static void verifyServices() throws InterruptedException, ExecutionException, TimeoutException {
        Checks.install();
        check(ServiceRegistry.contains(Bank.class), "C++ sets the bank in its service slot");

        Bank bank = ServiceRegistry.get(Bank.class);
        check(bank.total(40, 2).get(5, TimeUnit.SECONDS) == 42L, "An async C++ result completes the Java future");
        check(failure(bank.fail()) == PolyGlueStatus.ProviderFailed, "An async C++ failure fails the Java future with its status");

        ServiceRegistry.clear(Bank.class);
        check(!ServiceRegistry.contains(Bank.class), "Clearing the slot empties it");

        check(failure(bank.total(1, 1)) == PolyGlueStatus.MissingService, "A call on an empty slot fails with MissingService");

        ServiceRegistry.set(Clock.class, new JavaClock());
        check(Checks.verifyClock() == 1, "C++ calls the Java clock and waits for its async answer");
        ServiceRegistry.clear(Clock.class);
    }

    // create() opens a new C++ bank each time, and shared() always returns the one shared bank, whose async operations Java awaits.
    private static void verifyFactories() throws InterruptedException, ExecutionException, TimeoutException {
        Bank shared = Bank.shared();
        int opened = Bank.opened();
        check(Bank.shared().total(20, 22).get(5, TimeUnit.SECONDS) == 42L, "The shared bank completes an async call");
        check(Bank.opened() == opened, "shared() returns the bank it already opened");

        Bank created = Bank.create();
        check(Bank.opened() == opened + 1, "create() opens a new bank");
        check(created.total(1, 2).get(5, TimeUnit.SECONDS) == 3L, "A created bank completes an async call");
        check(shared.total(2, 3).get(5, TimeUnit.SECONDS) == 5L, "The first shared reference still works");
    }

    private static Member member(String name, short age, Instant seen) {
        UUID id = UUID.fromString("ff000000-0000-4000-8000-000000000001");
        byte[] avatar = {1, 2, 0};
        BigInteger limit = new BigInteger("18446744073709551615");
        Access access = Access.Read.or(Access.Audit);
        return new Member(id, name, avatar, age, 65535, 4294967295L, limit, Long.MIN_VALUE, (byte) -128, (short) -32768, Float.NaN, -0.0, Tier.Frozen, access, LocalDate.of(1, 1, 1), seen, Duration.ofNanos(Long.MAX_VALUE), "ana", null, true);
    }

    private static PolyGlueRuntimeError error(Runnable call) {
        try {
            call.run();
        } catch (PolyGlueRuntimeError failure) {
            return failure;
        }

        throw new IllegalStateException("The call must fail");
    }

    private static PolyGlueStatus status(Runnable call) {
        try {
            call.run();
            return PolyGlueStatus.Ok;
        } catch (PolyGlueRuntimeError error) {
            return error.status();
        }
    }

    private static PolyGlueStatus failure(CompletableFuture<?> future) throws InterruptedException, TimeoutException {
        try {
            future.get(5, TimeUnit.SECONDS);
            return PolyGlueStatus.Ok;
        } catch (ExecutionException error) {
            return error.getCause() instanceof PolyGlueRuntimeError ? ((PolyGlueRuntimeError) error.getCause()).status() : PolyGlueStatus.InternalError;
        }
    }

    private static void check(boolean condition, String message) {
        if (!condition) {
            throw new IllegalStateException(message);
        }
    }

    // Counts the characters of each message so C++ can check the answer.
    // The notifier refuses every message, so its failure crosses into C++ and back to the Java caller.
    private static final class RefusingNotifier implements Notifier {
        @Override
        public int deliver(String message) {
            throw new IllegalStateException("The notifier refused");
        }
    }

    private static final class JavaNotifier implements Notifier {
        private volatile String storedLastMessage = "";

        @Override
        public int deliver(String message) {
            storedLastMessage = message;
            return message.length();
        }

        String lastMessage() {
            return storedLastMessage;
        }
    }

    // Answers later on another thread, so C++ waits for a Java future that another thread completes.
    private static final class JavaClock implements Clock {
        @Override
        public Instant now() {
            return NOW;
        }

        @Override
        public CompletableFuture<Instant> later(Duration by) {
            return CompletableFuture.supplyAsync(() -> NOW.plus(by));
        }
    }
}
