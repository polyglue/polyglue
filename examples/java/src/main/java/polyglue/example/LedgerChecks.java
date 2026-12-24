package polyglue.example;

import java.math.BigInteger;
import java.time.Duration;
import java.time.Instant;
import java.time.LocalDate;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;
import java.util.UUID;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CopyOnWriteArrayList;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.Flow;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import java.util.stream.Collectors;
import java.util.stream.Stream;
import polyglue.example.ledger.Agenda;
import polyglue.example.ledger.Animal;
import polyglue.example.ledger.Bank;
import polyglue.example.ledger.Basket;
import polyglue.example.ledger.Board;
import polyglue.example.ledger.Brand;
import polyglue.example.ledger.Cashier;
import polyglue.example.ledger.Checks;
import polyglue.example.ledger.Clinic;
import polyglue.example.ledger.ColdLarder;
import polyglue.example.ledger.Clock;
import polyglue.example.ledger.Crowd;
import polyglue.example.ledger.Darkroom;
import polyglue.example.ledger.Decline;
import polyglue.example.ledger.Desk;
import polyglue.example.ledger.Dog;
import polyglue.example.ledger.Donor;
import polyglue.example.ledger.InstantPayout;
import polyglue.example.ledger.Inventory;
import polyglue.example.ledger.Kennel;
import polyglue.example.ledger.Kitchen;
import polyglue.example.ledger.Label;
import polyglue.example.ledger.Make;
import polyglue.example.ledger.Ledger;
import polyglue.example.ledger.LedgerConstants;
import polyglue.example.ledger.Member;
import polyglue.example.ledger.MemberPage;
import polyglue.example.ledger.Notifier;
import polyglue.example.ledger.OvenTimer;
import polyglue.example.ledger.Packer;
import polyglue.example.ledger.Parcel;
import polyglue.example.ledger.PageString;
import polyglue.example.ledger.Payment;
import polyglue.example.ledger.Payout;
import polyglue.example.ledger.Portion;
import polyglue.example.ledger.Post;
import polyglue.example.ledger.Progress;
import polyglue.example.ledger.Readings;
import polyglue.example.ledger.Receipt;
import polyglue.example.ledger.Refuge;
import polyglue.example.ledger.Resident;
import polyglue.example.ledger.Row;
import polyglue.example.ledger.Seat;
import polyglue.example.ledger.Sharing;
import polyglue.example.ledger.Sighting;
import polyglue.example.ledger.Snapshot;
import polyglue.example.ledger.Sorter;
import polyglue.example.ledger.Statistics;
import polyglue.example.ledger.Survey;
import polyglue.example.ledger.Tag;
import polyglue.example.ledger.TallyDataRef;
import polyglue.example.ledger.TallyListPortion;
import polyglue.example.ledger.TallyOptionalPortion;
import polyglue.example.ledger.TallyPortion;
import polyglue.example.ledger.TallyScale;
import polyglue.example.ledger.TareScale;
import polyglue.example.ledger.Tier;
import polyglue.example.ledger.Triage;
import polyglue.example.ledger.Vault;
import polyglue.example.ledger.Verdict;
import polyglue.example.ledger.Visitor;
import polyglue.example.ledger.Volunteer;
import polyglue.example.ledger.Voucher;
import polyglue.example.ledger.Walk;
import polyglue.example.pantry.Diet;
import polyglue.example.pantry.Item;
import polyglue.example.pantry.Measure;
import polyglue.example.pantry.Scale;
import polyglue.example.pantry.Score;
import polyglue.example.pantry.Timer;
import polyglue.support.CancellationSource;
import polyglue.support.CancellationToken;
import polyglue.support.PolyGlueData;
import polyglue.support.PolyGlueResult;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import polyglue.support.PolyGlueWeakRef;
import polyglue.support.ServiceRegistry;

// Calls a C++ ledger from Java and lets C++ call Java implementations, with every value kind the Java bindings map.
public final class LedgerChecks {
    private static final Instant NOW = Instant.parse("2026-12-01T10:15:30.123456Z");

    private LedgerChecks() {}

    public static void main(String[] arguments) throws InterruptedException, ExecutionException, TimeoutException {
        try {
            verifyValues();
            verifyCollections();
            verifyKeyed();
            verifyAgenda();
            verifyVerdicts();
            verifyConstants();
            verifyVariantsAndResults();
            verifyCallbacks();
            verifyInheritance();
            verifyAsyncInheritance();
            verifyCancellation();
            verifyStreams();
            StreamLifecycleChecks.verify();
            verifyBuffers();
            verifyWeakReferences();
            verifyImports();
            verifyReferences();
            verifyRelease();
            verifyServices();
            AsyncLifecycleChecks.verify();
            verifyFactories();
            CameraChecks.verify();
            SubscriptionsChecks.verify();
            verifyClose();
            ClosedCallerChecks.verify();
        } finally {
            ServiceRegistry.drainDeferredReleases();
        }

        System.out.println("Java values, collections, interfaces, statics, services and async passed");
    }

    // Closing takes every service and observation Java set, and it stays pending while a C++ bank keeps a Java label. A closing JVM only releases what it holds, so Java releases the bank. The close finishes when native code and the collector dropped every Java object, and the next implementation attaches the JVM again.
    private static void verifyClose() throws InterruptedException, ExecutionException, TimeoutException {
        // The shared bank lives as long as the process, so it gives back the label of an earlier check first.
        Bank.shared().unstack();
        Bank bank = Bank.create();
        check("k!".equals(bank.stack(new Parcel("kept", text -> "k" + "!", null)).get(5, TimeUnit.SECONDS)), "The bank keeps a Java label");
        java.util.concurrent.atomic.AtomicInteger changes = new java.util.concurrent.atomic.AtomicInteger();
        polyglue.support.ServiceChanges observation = ServiceRegistry.observe(Scale.class, changes::incrementAndGet);
        ServiceRegistry.set(Triage.class, new JavaTriage());
        check(status(() -> ServiceRegistry.close(-1)) == PolyGlueStatus.InvalidArgument, "A negative time limit is refused");
        check(status(() -> ServiceRegistry.close(50)) == PolyGlueStatus.DrainPending, "Closing Java waits for the label the C++ bank keeps");
        check(!ServiceRegistry.contains(Triage.class), "Closing Java clears the services it set at once");
        check(status(() -> ServiceRegistry.set(Triage.class, new JavaTriage())) == PolyGlueStatus.ClosedAttachment, "A closing JVM takes no new implementation");
        check(status(() -> bank.restack("k")) == PolyGlueStatus.ClosedAttachment, "A closing JVM calls no C++ object");
        bank.release();
        long deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(30);
        PolyGlueStatus closed = PolyGlueStatus.DrainPending;

        while (closed == PolyGlueStatus.DrainPending && System.nanoTime() < deadline) {
            System.gc();
            closed = status(() -> ServiceRegistry.close(100));
        }

        check(closed == PolyGlueStatus.Ok, "Closing Java drains every object native code held");
        ServiceRegistry.set(Scale.class, new JavaTareScale());
        check(changes.get() == 1, "Closing Java ends its observations");
        observation.close();
        check(ServiceRegistry.contains(Scale.class), "The next implementation attaches Java again");
        ServiceRegistry.clear(Scale.class);
    }

    private static void verifyValues() {
        Member member = member("Ana", (short) 255, Instant.parse("1969-12-31T23:59:59.999999Z"));

        Ledger ledger = Ledger.create("bank");
        Receipt receipt = ledger.save(member);
        check(receipt.member().equals(member) && "bank".equals(receipt.note()), "A record with every value kind round-trips exactly");
        check(receipt.total() == Long.MIN_VALUE + 4294967295L, "C++ reads the extreme signed and unsigned values");
        check(receipt.member().sharing().rawValue() == (1 | 0x80000000) && receipt.member().tier() == Tier.FROZEN, "Flags keep bit 31 and a negative enum keeps its value");
        check(Double.doubleToRawLongBits(receipt.member().score()) == Double.doubleToRawLongBits(-0.0) && Float.isNaN(receipt.member().rating()), "Floats keep their bits");
        check(member.equals(ledger.find("Ana")) && ledger.find("Bob") == null && ledger.count() == 1L, "An optional record and an unsigned count come back");
        check(status(() -> ledger.save(member("Big", (short) 256, NOW))) == PolyGlueStatus.InvalidArgument, "An unsigned value outside its range is rejected");
        check(status(() -> ledger.save(member("Fine", (short) 1, NOW.plusNanos(1)))) == PolyGlueStatus.PrecisionLoss, "A timestamp finer than a microsecond is rejected");
        check(status(() -> ledger.save(member("\uD800", (short) 1, NOW))) == PolyGlueStatus.InvalidArgument, "Text with an unpaired surrogate is rejected");
    }

    // Arrays and lists of every element kind make a round trip, and a record keeps its own copies of them.
    private static void verifyCollections() {
        Statistics statistics = Statistics.create();
        int[] samples = {Integer.MIN_VALUE, 0, Integer.MAX_VALUE};
        List<byte[]> blobs = List.of(new byte[] {1, 2}, new byte[0]);
        Readings readings = new Readings(samples, new boolean[] {true, false}, new double[] {-0.0, 1.5}, new long[] {0L, 4294967295L}, List.of(BigInteger.ZERO, new BigInteger("18446744073709551615")), List.of(Tier.GOLD, Tier.FROZEN), List.of("a", "", "\u00e9"), blobs, List.of((short) -1, (short) 7), List.of(List.of(1, 2), List.of()), List.of(member("Ana", (short) 255, NOW)));
        samples[0] = 1;
        blobs.get(0)[0] = 9;

        Readings echoed = statistics.echo(readings);
        check(echoed.equals(readings) && echoed.hashCode() == readings.hashCode(), "A record with every array and list kind round-trips exactly");
        check(echoed.samples()[0] == Integer.MIN_VALUE && echoed.blobs().get(0)[0] == 1, "A record keeps its own copies of arrays and bytes");
        check(echoed.grid().get(0).get(1) == 2 && echoed.members().get(0).name().equals("Ana"), "Nested lists and lists of records come back");
        check(echoed.totals().get(1).equals(new BigInteger("18446744073709551615")) && echoed.counters()[1] == 4294967295L, "Unsigned elements keep their full range");
        check(statistics.echo(new Readings(new int[0], new boolean[0], new double[0], new long[0], List.of(), List.of(), List.of(), List.of(), null, List.of(), List.of())).marks() == null, "Empty arrays, empty lists and a missing optional list come back");
        check(statistics.sum(new long[] {1L, 2L, 3L}) == 6L, "C++ reads a scalar array");
        check(statistics.reversed(List.of("x", "y", "z")).equals(List.of("z", "y", "x")), "A list of text comes back from C++");
        check(Arrays.equals(statistics.shares(List.of(Sharing.READ, Sharing.AUDIT)), new short[] {255, 255}), "A list of flags crosses and an unsigned array comes back");
        check(status(() -> statistics.echo(new Readings(samples, new boolean[0], new double[0], new long[] {4294967296L}, List.of(), List.of(), List.of(), List.of(), null, List.of(), List.of()))) == PolyGlueStatus.InvalidArgument, "An unsigned element outside its range is rejected");
    }

    // Results cross inside records, optionals and lists, as parameters and through an async operation.
    private static void verifyVerdicts() throws InterruptedException, ExecutionException, TimeoutException {
        Statistics statistics = Statistics.create();
        Verdict verdict = new Verdict(PolyGlueResult.success(4), PolyGlueResult.failure("late"), List.of(PolyGlueResult.success(1), PolyGlueResult.failure(Decline.BLOCKED)), null);
        Verdict reviewed = statistics.review(verdict);
        check(reviewed.points().equals(PolyGlueResult.success(5)) && reviewed.note().equals(PolyGlueResult.failure("late")) && reviewed.pending() == null, "A reviewed verdict keeps its failures and updates its successes");
        check(reviewed.history().equals(List.of(PolyGlueResult.failure(Decline.BLOCKED), PolyGlueResult.success(1))), "A list of results keeps every outcome");
        PolyGlueResult<Long, Decline> step = PolyGlueResult.success(1L << 40);
        PolyGlueResult<Long, Decline> blocked = PolyGlueResult.failure(Decline.BLOCKED);
        check(statistics.repeat(step).equals(List.of(step, step)) && statistics.repeat(blocked).equals(List.of(blocked, blocked)) && statistics.repeat(null).isEmpty(), "A result that only an optional and a list hold crosses both ways");
        check(statistics.pick(PolyGlueResult.success(3)).equals(PolyGlueResult.success(6)) && statistics.pick(PolyGlueResult.failure(Decline.EXPIRED)).equals(PolyGlueResult.failure(Decline.EXPIRED)) && statistics.pick(null) == null, "An optional result crosses both ways");
        check(statistics.close(PolyGlueResult.success(null)).equals("done") && statistics.close(PolyGlueResult.failure("rain")).equals("rain"), "A result parameter crosses");
        List<PolyGlueResult<Integer, Decline>> ranked = Bank.shared().rank(verdict, List.of(PolyGlueResult.success(7), PolyGlueResult.failure(Decline.EXPIRED))).get(5, TimeUnit.SECONDS);
        check(ranked.equals(List.of(PolyGlueResult.success(4), PolyGlueResult.failure(Decline.EXPIRED), PolyGlueResult.success(7))), "An async operation takes and completes with results");
    }

    // Lists of dates, instants, durations, uuid values, sets and maps keep every element in order, and a list keeps duplicate ids.
    private static void verifyAgenda() {
        Voucher defaults = new Voucher("spring", LocalDate.of(2028, 2, 29), Instant.ofEpochSecond(-1, 999_999_000), Duration.ofMinutes(90), new byte[] {0, 127, -1}, Instant.parse("9999-12-31T23:59:59.999999Z"), Duration.ofNanos(Long.MIN_VALUE), new byte[] {1, 2});
        check(new Voucher("spring").equals(defaults), "A voucher takes the exact defaults of its dates, times and bytes");

        Statistics statistics = Statistics.create();
        UUID low = UUID.fromString("00000000-0000-4000-8000-0000000000ff");
        UUID high = UUID.fromString("ff000000-0000-4000-8000-000000000001");
        Agenda agenda = new Agenda(List.of(LocalDate.of(1, 1, 1), LocalDate.of(9999, 12, 31)), List.of(Instant.ofEpochSecond(0, 1000), Instant.ofEpochSecond(-1)), List.of(Duration.ofNanos(-7)), List.of(low, high, low), List.of(Set.of("oak"), Set.of()), List.of(Map.of("oak", 2), Map.of()));
        Agenda reversed = statistics.reverse(agenda);
        check(reversed.days().equals(List.of(LocalDate.of(9999, 12, 31), LocalDate.of(1, 1, 1))) && reversed.starts().equals(List.of(Instant.ofEpochSecond(-1), Instant.ofEpochSecond(0, 1000))) && reversed.lengths().equals(List.of(Duration.ofNanos(-7))), "Lists of dates, instants and durations keep every value in order");
        check(reversed.ids().equals(List.of(low, high, low)) && reversed.groups().equals(List.of(Set.of(), Set.of("oak"))) && reversed.tables().equals(List.of(Map.of(), Map.of("oak", 2))), "Lists of uuid values, sets and maps keep each element");
        check(status(() -> statistics.reverse(new Agenda(List.of(LocalDate.of(1, 1, 1)), List.of(Instant.ofEpochSecond(0, 1)), List.of(), List.of(), List.of(), List.of()))) == PolyGlueStatus.PrecisionLoss, "An instant finer than a microsecond in a list is rejected");
    }

    // Sets and maps of every key and value kind make a round trip, and native code reads them as its own ordered containers.
    private static void verifyKeyed() {
        Statistics statistics = Statistics.create();
        Map<Integer, Long> levels = new HashMap<>();
        levels.put(65535, -1L);
        levels.put(0, null);
        Inventory inventory = new Inventory(Set.of("fruit", "fresh"), Map.of("apple", 3, "pear", -1), Map.of(Tier.GOLD, new byte[] {7}), levels, Map.of("top", List.of(1, 2)));

        Inventory counted = statistics.count(inventory);
        check(counted.equals(inventory) && counted.hashCode() == inventory.hashCode(), "A record with every set and map kind round-trips exactly");
        check(counted.levels().containsKey(0) && counted.levels().get(0) == null && counted.levels().get(65535) == -1L, "A map keeps an absent optional value and the full unsigned key range");
        check(counted.pictures().get(Tier.GOLD)[0] == 7, "A map of bytes comes back");
        check(statistics.tally(List.of("a", "b", "a")).equals(Map.of("a", 2L, "b", 1L)), "C++ returns a map with unsigned values");
        check(statistics.unique(Set.of(Long.MIN_VALUE, 0L, Long.MAX_VALUE)).equals(Set.of(Long.MIN_VALUE, 0L, Long.MAX_VALUE)), "A set of extreme values round-trips");

        Map<String, Integer> broken = new HashMap<>();
        broken.put("apple", null);
        check(status(() -> statistics.count(new Inventory(Set.of(), broken, Map.of(), Map.of(), Map.of()))) == PolyGlueStatus.InvalidArgument, "A missing map value is rejected");
        check(status(() -> statistics.count(new Inventory(Set.of(), Map.of(), Map.of(), Map.of(65536, 1L), Map.of()))) == PolyGlueStatus.InvalidArgument, "An unsigned key outside its range is rejected");
    }

    // Constants keep their exact values, an array constant is a new copy on every read and a shorter constructor fills in the declared defaults.
    private static void verifyConstants() {
        check(LedgerConstants.LOWEST == Long.MIN_VALUE && LedgerConstants.HIGHEST.equals(new BigInteger("18446744073709551615")) && LedgerConstants.WIDE == 4294967295L && LedgerConstants.SMALL == Byte.MIN_VALUE, "Integer constants keep their full range");
        check(Double.doubleToRawLongBits(LedgerConstants.NEGATIVE_ZERO) == Long.MIN_VALUE && LedgerConstants.SMALLEST == Float.MIN_VALUE, "Float constants keep their bits");
        check("Caf\u00e9".equals(LedgerConstants.GREETING) && LedgerConstants.FAVORITE == Tier.GOLD && LedgerConstants.WORDS.equals(List.of("one", "two")) && LedgerConstants.STEPS.equals(List.of((short) 0, (short) 255)), "Text, enum and list constants come through");
        check(LedgerConstants.RETRIES == -3 && LedgerConstants.MISSING == null, "Optional constants come through");

        long[] limits = LedgerConstants.limits();
        limits[0] = 0;
        check(LedgerConstants.limits()[0] == Long.MIN_VALUE && Arrays.equals(LedgerConstants.signature(), new byte[] {80, 0, (byte) 255}), "An array constant is a new copy on every read");

        Basket basket = new Basket("Ana");
        check(basket.equals(new Basket("Ana", 1, -0.0f, Tier.FROZEN, List.of("new"), new int[] {1, 65535}, null)), "A shorter constructor fills in the declared defaults");
    }

    // Every variant case round-trips, C++ returns business results to Java and a Java cashier returns them to C++.
    private static void verifyVariantsAndResults() {
        Statistics statistics = Statistics.create();
        List<Payment> payments = List.of(Payment.Cash.INSTANCE, new Payment.Card("visa"), new Payment.Points(4294967295L), new Payment.Slip(new byte[] {1, 2}), new Payment.Split(List.of(3, -4)));

        for (Payment payment : payments) {
            check(statistics.settle(payment).equals(PolyGlueResult.success(payment)), "The variant case " + payment + " round-trips inside a successful result");
        }

        check(statistics.settle(new Payment.Card("blocked")).equals(PolyGlueResult.failure(Decline.BLOCKED)), "C++ declines with a typed error");
        check(statistics.cancel(1) instanceof PolyGlueResult.Success<Void, String> done && done.value() == null, "A success without a value comes back");
        check(statistics.cancel(-1) instanceof PolyGlueResult.Failure<Void, String> failed && "unknown payment".equals(failed.error()), "A text error comes back");
        check(status(() -> statistics.settle(new Payment.Points(4294967296L))) == PolyGlueStatus.InvalidArgument, "A variant value outside its range is rejected");
        check(Checks.verifyCashier(new JavaCashier()) == 1, "C++ reads the business results a Java cashier returns");

        PageString names = new PageString(List.of("a", "b"), 9);
        check(statistics.echoPage(names).equals(names), "A generic record instance without a specialize name round-trips");
        check(statistics.countMembers(new MemberPage(List.of(member("Ana", (short) 1, NOW)), 3)) == 103, "A generic record instance takes the class name of its specialize name");
    }

    // The thread that started an async call ends before the call does, so its JNI environment is gone when the call completes.
    private static void verifyEndedThread(Clinic clinic) throws InterruptedException, ExecutionException, TimeoutException {
        CancellationSource source = new CancellationSource();
        CancellationToken token = source.token();
        CompletableFuture<CompletableFuture<String>> started = new CompletableFuture<>();
        Thread starter = new Thread(() -> started.complete(clinic.treat("slow", token)));
        starter.start();
        starter.join();

        CompletableFuture<String> pending = started.get(10, TimeUnit.SECONDS);
        check(clinic.waiting() && !pending.isDone(), "A treatment outlives the thread that started it");

        source.cancel();
        check(error(pending).getStatus() == PolyGlueStatus.Cancelled, "A treatment ends after the thread that started it ended");
        clinic.drop();
    }

    // Java lambdas reach C++ with each lifetime, and a Java sorter calls the scoped C++ lambdas it receives.
    private static void verifyCallbacks() {
        Packer packer = Packer.create();
        int[] seen = {0};
        check(packer.pack(5, (done, total) -> ++seen[0] < 3) == 2 && seen[0] == 3, "A scoped lambda answers every call during its operation");
        check(packer.pack(3, (done, total) -> packer.pack(2, (inner, count) -> true) == 2) == 3, "A lambda calls C++ again with a lambda of its own");

        packer.keep((done, total) -> done == 7);
        check(packer.fire(7) && !packer.fire(8), "A retained lambda answers after the call that passed it");
        packer.forget();

        check("go!".equals(packer.once(text -> text + "!", "go")), "A one-shot lambda answers once and refuses a second call");
        check(status(() -> packer.pack(1, (done, total) -> { throw new IllegalStateException("stop"); })) == PolyGlueStatus.ProviderFailed, "A lambda failure reaches C++ and comes back");
        check("ok".equals(packer.check(new JavaSorter())), "A Java sorter calls the scoped C++ lambdas it receives");
        Notifier[] reached = {null};
        check(packer.reach(notifier -> {
            reached[0] = notifier;
            return notifier.deliver("hi");
        }) == 2 && reached[0].deliver("again") == 5, "A Java lambda receives a C++ notifier and keeps it after the call");
        JavaNotifier made = new JavaNotifier();
        check(packer.make(channel -> made) == 5 && "hello".equals(made.lastMessage()), "C++ delivers through the Java notifier a Java lambda returns");
        check(packer.survey(4, (count, progress) -> {
            int accepted = 0;

            for (int done = 1; done <= count; done++) {
                accepted += progress.invoke(done, count) ? 1 : 0;
            }

            return accepted;
        }) == 3, "A Java lambda receives a C++ progress callback and calls it");
        check("#a#b".equals(packer.brand(prefix -> text -> prefix + text)), "C++ calls the label a Java lambda returns");
        check("a!".equals(packer.wrap(new Parcel("java", text -> text + "!", null))) && "z!".equals(packer.rewrap("z")), "C++ keeps a Java label inside a parcel after the call");
        Parcel parcel = packer.parcel("#");
        check("#x".equals(parcel.label().invoke("x")) && "y?".equals(parcel.spare().invoke("y")), "Java calls the C++ labels inside a returned parcel");
        check("1x2x".equals(packer.tally(List.of(text -> "1" + text, text -> "2" + text))), "C++ calls a list of Java labels");
        List<Label> labels = packer.labels(List.of("a", "b"));
        check(labels.size() == 2 && "ax".equals(labels.get(0).invoke("x")) && "bx".equals(labels.get(1).invoke("x")), "Java calls a returned list of C++ labels");
        check(packer.attempt("t") instanceof PolyGlueResult.Success<Label, Decline> attempted && "tx".equals(attempted.value().invoke("x")) && packer.attempt("") instanceof PolyGlueResult.Failure<Label, Decline>, "Java calls a C++ label inside a result");
        check(packer.maybe(3, null) == -1 && packer.maybe(3, (done, total) -> done != 2) == 2, "Java passes an absent and a present optional progress callback");
        check("p".equals(packer.tag(new Tag.Plain("p"))) && "-".equals(packer.tag(new Tag.Spare(null))) && "1x2x".equals(packer.tag(new Tag.Many(List.of(text -> "1" + text, text -> "2" + text)))), "C++ reads Java labels in variant cases");
        check("a!".equals(packer.tag(new Tag.Named(text -> text + "!"))) && "z!".equals(packer.retag("z")), "C++ keeps a Java label inside a variant after the call");
        check(packer.tagOf("#") instanceof Tag.Named tagOf && "#x".equals(tagOf.value().invoke("x")), "Java calls the C++ label inside a returned variant");
        check("a1b2".equals(packer.board(Map.of("b", text -> text + "2", "a", text -> text + "1"))), "C++ calls a map of Java labels");
        Map<String, Label> boards = packer.boards(List.of("m", "n"));
        check(boards.size() == 2 && "mx".equals(boards.get("m").invoke("x")) && "nx".equals(boards.get("n").invoke("x")), "Java calls a returned map of C++ labels");
        Progress pace = packer.pacer(2);
        check(pace.invoke(1, 3) && !pace.invoke(2, 3), "Java calls the progress callback C++ returns after the call");
    }

    // A resident C++ hands out as its root interface casts down to what its C++ object offers, and C++ casts a Java visitor down to a volunteer.
    private static void verifyInheritance() {
        Refuge refuge = Refuge.create();
        Resident rex = refuge.admit("Rex", true);
        Resident shelly = refuge.admit("Shelly", false);
        Dog dog = Dog.cast(rex);
        Animal turtle = Animal.cast(shelly);

        check(dog != null && "woof woof".equals(dog.bark(2)) && dog.legs() == 4 && "Rex".equals(dog.name()), "A resident casts down to a dog and calls every inherited operation");
        check("Sir Rex".equals(dog.name(true)), "Java calls the C++ overload of an inherited operation");
        check(turtle != null && Dog.cast(turtle) == null, "A cast to an interface the C++ object does not offer returns null");
        check("Rex has 4 legs and is woof".equals(refuge.describe(dog)) && "Shelly has 4 legs and is quiet".equals(refuge.describe(turtle)), "C++ casts the animals Java passes back");
        check("hello Ana".equals(refuge.greet(new JavaVisitor("Ana"))), "A Java visitor reaches C++ as its base interface");
        check("thanks volunteer Bo for 6 hours".equals(refuge.greet(new JavaVolunteer("Bo"))), "C++ casts a Java volunteer passed as a visitor down to a volunteer and calls the overload of its inherited nickname");
        check(refuge.isDonor(new JavaDonor()) && !refuge.isDonor(new JavaVisitor("Di")), "C++ casts a Java donor passed as a visitor down to a donor");
    }

    // Interfaces with async operations inherit: a derived reference runs the async operations it inherits, and a derived implementation keeps its view when it crosses or is stored as a base.
    private static void verifyAsyncInheritance() throws InterruptedException, ExecutionException, TimeoutException {
        Refuge refuge = Refuge.create();
        InstantPayout cppPayout = refuge.instantPayout();
        check(cppPayout.wire(100).get(5, TimeUnit.SECONDS) == 75 && "paid".equals(cppPayout.receipt().get(5, TimeUnit.SECONDS)) && cppPayout.fee() == 25, "A C++ instant payout runs its own and its inherited async operations");
        Payout asPayout = cppPayout;
        InstantPayout castBack = InstantPayout.cast(asPayout);
        check(castBack != null && castBack.fee() == 25, "A C++ instant payout held as a payout casts back");
        check(refuge.isInstant(new JavaInstantPayout()), "A Java instant payout passed as a payout binds as an instant payout");

        ServiceRegistry.set(Payout.class, new JavaInstantPayout());
        Payout stored = ServiceRegistry.get(Payout.class);
        InstantPayout storedInstant = InstantPayout.cast(stored);
        check(stored.wire(100).get(5, TimeUnit.SECONDS) == 90 && storedInstant != null && "sent".equals(storedInstant.receipt().get(5, TimeUnit.SECONDS)), "A Java instant payout stored as a payout runs its inherited operation through C++ and casts back");
        ServiceRegistry.clear(Payout.class);

        ServiceRegistry.set(Visitor.class, new JavaDonor());
        Donor donor = Donor.cast(ServiceRegistry.get(Visitor.class));
        check(donor != null && donor.pledge().get(5, TimeUnit.SECONDS) == 500 && "Cy".equals(donor.nickname()), "A Java donor stored as a visitor keeps its async operation");
        ServiceRegistry.clear(Visitor.class);
    }

    // Java passes tokens to sync and async C++ calls, cancelling ends a waiting call, and a Java triage reads the tokens C++ lends it.
    private static void verifyCancellation() throws InterruptedException, ExecutionException, TimeoutException {
        Clinic clinic = Clinic.create();
        CancellationSource source = new CancellationSource();
        CancellationToken token = source.token();

        check(!token.isCancelled() && "checked rex".equals(clinic.checkup("rex", token)), "A checkup sees a live token");
        check("treated rex".equals(clinic.treat("rex", token).get(10, TimeUnit.SECONDS)), "An async call that finishes at once ignores its token");

        CompletableFuture<String> slow = clinic.treat("slow", token);
        check(clinic.waiting(), "The slow treatment waits");
        source.cancel();
        source.cancel();

        try {
            slow.get(10, TimeUnit.SECONDS);
            throw new IllegalStateException("Expected the slow treatment to be cancelled");
        } catch (ExecutionException error) {
            check(error.getCause() instanceof PolyGlueRuntimeError failure && failure.getStatus() == PolyGlueStatus.Cancelled, "Cancelling the declared token ends the slow treatment");
        }

        clinic.drop();
        check(token.isCancelled() && status(() -> clinic.checkup("rex", token)) == PolyGlueStatus.Cancelled, "A cancelled token stops a call before it enters C++");
        check(error(clinic.treat("slow", token)).getStatus() == PolyGlueStatus.Cancelled && !clinic.waiting(), "A cancelled token stops an async call before it enters C++");

        verifyEndedThread(clinic);

        CancellationSource other = new CancellationSource();
        CancellationToken kept = other.token();
        other.release();
        other.release();
        check(!kept.isCancelled() && "checked max".equals(clinic.checkup("max", kept)), "Releasing a source never cancels its tokens");
        check(status(other::cancel) == PolyGlueStatus.StaleHandle, "A released source is stale");

        kept.release();
        check(status(() -> clinic.checkup("max", kept)) == PolyGlueStatus.StaleHandle, "A released token is stale");
        check(Checks.verifyTriage(new JavaTriage()) == 1, "A Java triage reads the tokens C++ lends it");
        token.release();
        source.release();
    }

    // Waits until no C++ walk stream produces. A publisher nobody refers to ends only when the collector runs.
    private static boolean walksStopped() throws InterruptedException {
        long deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(10);

        while (Kennel.walking() != 0 && System.nanoTime() < deadline) {
            System.gc();
            Thread.sleep(10);
        }

        return Kennel.walking() == 0;
    }

    // Java subscribes to C++ streams of records, text and scalars, a subscriber that cancels early stops the producer, and a failed stream reaches onError.
    private static void verifyStreams() throws ExecutionException, InterruptedException, TimeoutException {
        Kennel kennel = Kennel.create();
        Collector<Walk> walks = new Collector<Walk>(Integer.MAX_VALUE);
        kennel.walks(4).subscribe(walks);
        walks.await();
        check(walks.completed() && walks.items().size() == 4, "Every walk arrives and the stream completes");

        Walk third = walks.items().get(2);
        check("dog 2".equals(third.dog()) && third.minutes() == 20 && third.tags().equals(List.of("park", "xx")) && third.rating() == 2 && walks.items().get(1).rating() == null, "A walk keeps its fields");

        Collector<String> names = new Collector<String>(Integer.MAX_VALUE);
        kennel.names().subscribe(names);
        check(names.await().items().equals(List.of("Rex", "", "\u00c9t\u00e9")), "Names arrive in order with empty and non-ASCII text");

        Collector<Integer> closures = new Collector<Integer>(Integer.MAX_VALUE);
        kennel.closures().subscribe(closures);
        check(closures.await().items().isEmpty() && closures.failure() instanceof PolyGlueRuntimeError failure && failure.getStatus() == PolyGlueStatus.ProviderFailed && "The kennel is closed".equals(failure.getMessage()), "A failed stream reaches onError with its producer's message");

        java.util.concurrent.Flow.Publisher<Walk> endless = kennel.walks(1000);
        Collector<Walk> early = new Collector<Walk>(2);
        endless.subscribe(early);
        check(early.await().items().size() == 2, "A subscriber takes two walks and cancels");

        check(walksStopped(), "Cancelling stops the producer");

        Collector<Walk> again = new Collector<Walk>(Integer.MAX_VALUE);
        endless.subscribe(again);
        check(again.await().failure() instanceof PolyGlueRuntimeError stale && stale.getStatus() == PolyGlueStatus.StaleHandle, "A publisher accepts one subscriber");

        // The producer runs ahead of the subscriber, so an item without demand would arrive at once.
        DemandSubscriber<Walk> batches = new DemandSubscriber<Walk>(List.of(1L, 3L, 2L, Long.MAX_VALUE));
        kennel.walks(50).subscribe(batches);
        check(batches.await().completed() && batches.items().size() == 50 && !batches.overran(), "A subscriber receives only the items it asked for");

        DemandSubscriber<Walk> refused = new DemandSubscriber<Walk>(List.of(2L, 0L));
        kennel.walks(1000).subscribe(refused);
        check(refused.await().failure() instanceof IllegalArgumentException && refused.items().size() == 2 && walksStopped(), "A request without items fails the subscriber and stops the producer");

        kennel.walks(1000);
        check(Kennel.walking() == 1 && walksStopped(), "The collector releases a publisher nobody subscribed to, which stops its producer");

        JavaBreeder breeder = new JavaBreeder();
        String followed = kennel.follow(breeder);
        check(followed.equals("pup 0:0,pup 1:1,pup 2:2,[Rex][][\u00c9t\u00e9]"), "C++ reads the items of Java publishers in order, not " + followed);
        check(kennel.trip(breeder) == PolyGlueStatus.InvalidState.getCode(), "A publisher that fails ends the stream with its status");

        Collector<String> rounds = new Collector<String>(Integer.MAX_VALUE);
        Clinic.create().rounds(3).get(10, TimeUnit.SECONDS).subscribe(rounds);
        check(rounds.await().items().equals(List.of("round 0", "round 1", "round 2")), "An async operation completes with a publisher of its stream");
        check(kennel.sample(breeder) == 3L, "C++ reads the first items of an endless Java publisher");
        long stopping = System.nanoTime() + TimeUnit.SECONDS.toNanos(10);

        while (!breeder.stopped() && System.nanoTime() < stopping) {
            Thread.sleep(10);
        }

        check(breeder.stopped(), "Cancelling a stream cancels the Java publisher");
        check(kennel.nicknames(breeder).equals("ann,bo"), "C++ reads the Java references a Java publisher produces");
        check(kennel.photoSizes(breeder) == 5L, "C++ reads the shared buffers a Java publisher produces");
        check(kennel.snapshotLabels(breeder).equals("a:12,b:345"), "C++ reads DataRef values inside the stream items of a Java publisher");
        // A PolyGlueData is writable only while it is the sole owner of its bytes, so the writes prove the stream released every owner it held for its items.
        breeder.streamedPhotos().forEach(photo -> photo.write(new byte[] {7, 7}));
        check(breeder.streamedPhotos().stream().allMatch(photo -> photo.toByteArray()[0] == 7 && photo.toByteArray()[1] == 7), "The glue keeps no owner of a DataRef a Java publisher streams inside a record");

        Collector<Resident> dogs = new Collector<Resident>(Integer.MAX_VALUE);
        kennel.dogs(2).subscribe(dogs);
        check(dogs.await().items().stream().map(Resident::name).toList().equals(List.of("dog 0", "dog 1")), "A stream of interface references keeps each C++ object");

        Collector<PolyGlueData> photos = new Collector<PolyGlueData>(Integer.MAX_VALUE);
        kennel.photos(3).subscribe(photos);
        check(photos.await().items().stream().map(photo -> photo.toByteArray().length).toList().equals(List.of(1, 2, 3)), "A stream of DataRef items shares each buffer");

        Collector<Snapshot> snapshots = new Collector<Snapshot>(Integer.MAX_VALUE);
        kennel.snapshots(2).subscribe(snapshots);
        List<Snapshot> received = snapshots.await().items();
        check(received.stream().map(Snapshot::label).toList().equals(List.of("print 0", "print 1")) && Arrays.equals(received.get(1).photo().toByteArray(), new byte[] {1, 9}), "Java reads DataRef values inside the stream items of a C++ stream");
    }

    // C++ reads and writes the bytes Java lends without a copy, keeps a shared reference, returns new storage and carries a DataRef inside a record.
    private static void verifyBuffers() {
        Darkroom darkroom = Darkroom.create();
        PolyGlueData photo = PolyGlueData.copyOf(new byte[] {1, 2, 3, (byte) 250});
        long copies = PolyGlueData.copyCount()[0];

        PolyGlueData middle = photo.slice(1, 2);
        check(darkroom.checksum(photo) == 256 && darkroom.checksum(middle) == 5, "C++ reads a lent view of the storage and of a slice");

        // A slice shares the storage, so it is released before C++ writes the photo.
        middle.release();
        darkroom.invert(photo);
        check(Arrays.equals(photo.toByteArray(), new byte[] {(byte) 254, (byte) 253, (byte) 252, 5}), "C++ writes a mutable view in place");
        check(PolyGlueData.copyCount()[0] == copies, "Lending a buffer never copies it");

        // C++ keeps a shared reference to the same storage, which nobody may write while it is shared.
        darkroom.keep(photo);
        check(status(() -> darkroom.invert(photo)) == PolyGlueStatus.InvalidState, "A write to shared storage reports an invalid state");
        photo.release();
        photo.release();
        check(status(photo::getSize) == PolyGlueStatus.StaleHandle, "A released PolyGlueData is stale");

        PolyGlueData kept = darkroom.kept();
        check(kept.getSize() == 4 && kept.toByteArray()[3] == 5, "C++ keeps the storage after Java releases its reference");

        PolyGlueData blank = darkroom.blank(3);
        check(Arrays.equals(blank.toByteArray(), new byte[3]), "C++ returns new zero-filled storage");
        check(darkroom.measure(new Snapshot("cat", PolyGlueData.allocate(5))) == 8, "A record lends its DataRef");

        Snapshot developed = darkroom.develop("dog");
        check("dog".equals(developed.label()) && developed.photo().getSize() == 4, "A record result adopts its DataRef");

        JavaRetoucher retoucher = new JavaRetoucher();
        check("6:111213:78".equals(Darkroom.retouch(retoucher)), "A Java implementation reads and writes lent views and hands C++ a DataRef");
        check(Arrays.equals(retoucher.pinned().toByteArray(), new byte[] {11, 12, 13}), "A Java implementation keeps a DataRef after its call");
        check(status(retoucher.measured()::getSize) == PolyGlueStatus.StaleHandle, "A view lent to a Java implementation ends with its call");

        PolyGlueData[] negatives = new PolyGlueData[1];
        String tinted = Darkroom.tint((tinting, negative) -> {
            byte[] bytes = tinting.toByteArray();

            for (int index = 0; index < bytes.length; index++) {
                bytes[index] += negative.toByteArray()[0];
            }

            tinting.write(bytes);
            negatives[0] = negative;
            return PolyGlueData.copyOf(new byte[] {4, 2});
        });
        check("101112:42".equals(tinted), "A Java lambda writes a lent view and hands C++ a DataRef");
        check(Arrays.equals(negatives[0].toByteArray(), new byte[] {9}), "A Java lambda keeps a DataRef after its call");

        PolyGlueData[] mounted = new PolyGlueData[1];
        String framed = Darkroom.frame(retoucher, snapshot -> {
            mounted[0] = snapshot.photo();
            return new Snapshot(snapshot.label() + " mounted", PolyGlueData.copyOf(new byte[] {7}));
        });
        check("321|6".equals(Darkroom.collect(retoucher)), "A Java implementation receives and returns a DataRef inside a list, an optional and a result");
        check(retoucher.kept().size() == 3 && retoucher.kept().get(0).toByteArray()[0] == 1 && retoucher.kept().get(1).toByteArray()[0] == 2 && retoucher.kept().get(2).toByteArray()[0] == 3, "A Java implementation keeps a DataRef from a list and a result after the call");
        check("dawn:5|noon:7".equals(Darkroom.catalog(retoucher)) && retoucher.kept().get(retoucher.kept().size() - 1).toByteArray()[0] == 6, "A Java implementation receives and returns a DataRef inside a map and keeps one after the call");
        Map<String, PolyGlueData> album = darkroom.albumOf(PolyGlueData.copyOf(new byte[] {3}));
        check(album.size() == 1 && album.get("photo").toByteArray()[0] == 3, "A Java caller receives a DataRef inside a map");
        List<PolyGlueData> bundled = darkroom.bundle(new Snapshot("dusk", PolyGlueData.copyOf(new byte[] {8})), PolyGlueData.copyOf(new byte[] {9}));
        check(bundled.size() == 2 && bundled.get(0).toByteArray()[0] == 8 && bundled.get(1).toByteArray()[0] == 9, "A Java caller passes and receives a DataRef inside a record, an optional and a list");
        PolyGlueResult<PolyGlueData, String> chosenPhoto = darkroom.choosePhoto(PolyGlueData.copyOf(new byte[] {4}));
        check(chosenPhoto instanceof PolyGlueResult.Success<PolyGlueData, String> success && success.value().toByteArray()[0] == 4 && darkroom.choosePhoto(null).equals(PolyGlueResult.failure("missing")), "A Java caller receives a DataRef inside a result");
        check("dawn framed:67|dusk mounted:7".equals(framed), "A Java implementation and lambda receive and return a DataRef inside a record");
        check(Arrays.equals(retoucher.framed().toByteArray(), new byte[] {5, 6}) && Arrays.equals(mounted[0].toByteArray(), new byte[] {5, 6}), "A Java implementation and lambda keep a DataRef from a record after the call");
    }

    // The ledger module imports the pantry module, so Java passes its records, enums, flags and interfaces through ledger operations in both directions.
    private static void verifyImports() throws InterruptedException, TimeoutException {
        Kitchen kitchen = Kitchen.create();
        Item flour = new Item("flour", 100);
        Item sugar = new Item("sugar", 5);
        Portion cooked = kitchen.cook(new Portion(flour, Measure.GRAM, Diet.VEGAN, List.of(sugar), null));
        check(cooked.item().equals(new Item("flour", 200)) && cooked.measure() == Measure.PIECE, "An imported record and enum cross both ways");
        check(cooked.diet().equals(Diet.VEGAN.or(Diet.GLUTEN)) && cooked.spare().equals(sugar) && cooked.extras().equals(List.of(sugar, new Item("flour", 200))), "Imported flags, optionals and lists cross both ways");

        Scale scale = kitchen.scale();
        check(scale.weigh(flour) == 105 && kitchen.weigh(scale, flour) == 1050, "A C++ implementation of an imported interface reaches Java and returns");
        check(kitchen.weigh(item -> item.grams() * 2, sugar) == 100, "A Java implementation of an imported interface reaches C++");
        check(kitchen.swap(List.of(Measure.GRAM, Measure.PIECE)).equals(List.of(Measure.PIECE, Measure.GRAM)), "Lists of imported enums cross both ways");
        check(kitchen.visit(new Score(80, 2)).equals(new Score(80, 3)), "A generic instance the pantry module owns keeps its specialize name in the importing module");
        TallyPortion recounted = kitchen.recount(new TallyPortion(cooked, 4));
        check(recounted.visits() == 5 && recounted.value().equals(cooked), "The ledger module creates an instance of the pantry module's generic record");
        TallyOptionalPortion last = kitchen.latest(new TallyListPortion(List.of(cooked), 2));
        check(last.visits() == 2 && cooked.equals(last.value()), "Instances over a list and an optional of records cross from Java");
        check(kitchen.latest(new TallyListPortion(List.of(), 0)).value() == null, "An empty history has no latest portion");
        TallyScale relayed = kitchen.relay(new TallyScale(item -> item.grams() * 2, 1));
        check(relayed.visits() == 2 && relayed.value().weigh(sugar) == 10, "An instance over an interface reference carries a Java scale through C++");
        TallyDataRef stamped = kitchen.stamp(new TallyDataRef(PolyGlueData.copyOf(new byte[] {1, 2, 3}), 1));
        check(stamped.visits() == 2 && Arrays.equals(stamped.value().toByteArray(), new byte[] {1, 2, 3}), "An instance over a DataRef carries Java bytes through C++");

        TareScale tareScale = kitchen.tareScale();
        check(tareScale.tare() == 7 && kitchen.tareOf(tareScale) == 7, "A C++ tare scale of this module crosses as the pantry scale and keeps its tare");
        check(kitchen.tareOf(new JavaTareScale()) == 3 && kitchen.tareOf(item -> item.grams()) == -1, "A Java tare scale keeps its tare when it crosses as the pantry scale, and a plain scale has none");
        TareScale reweighed = TareScale.cast(kitchen.reweigh(tareScale));
        check(reweighed != null && reweighed.tare() == 7 && TareScale.cast(kitchen.reweigh(item -> item.grams())) == null, "A scale returned as the pantry base casts back to the tare scale only when it is one");
        ServiceRegistry.set(Scale.class, new JavaTareScale());
        check(kitchen.tareOf(ServiceRegistry.get(Scale.class)) == 3, "A Java tare scale stored in the pantry scale slot keeps its tare");
        ServiceRegistry.clear(Scale.class);
        Timer timer = kitchen.timer();
        OvenTimer oven = OvenTimer.cast(timer);
        check(timer.seconds() == 90 && oven != null && oven.degrees() == 220, "A C++ oven timer crosses as the pantry timer and casts back");

        ColdLarder larder = kitchen.keep(new JavaLarder(List.of(flour, sugar)));
        check(larder.degrees() == 4 && larder.stock(null).equals(List.of(flour, sugar)) && larder.stock(sugar).equals(List.of(sugar)), "Inherited operations carry an optional item and a list of the pantry module");
        check(larder.named(Map.of("a", flour)).equals(new PolyGlueResult.Success<>(List.of(flour))) && larder.named(Map.of()).equals(new PolyGlueResult.Failure<>("empty")), "An inherited operation carries a map and a result of the pantry module");
        Collector<Item> deliveries = new Collector<>(10);
        larder.deliveries().subscribe(deliveries);
        check(deliveries.await().items().equals(List.of(flour, sugar)), "An inherited operation returns a stream of the pantry module");
    }

    private static void verifyReferences() throws InterruptedException, ExecutionException, TimeoutException {
        JavaNotifier notifier = new JavaNotifier();

        Ledger ledger = Ledger.create("bank");
        check(ledger.announce(notifier, "hi") == 8 && "bank: hi".equals(notifier.lastMessage()), "C++ calls a Java notifier passed as an argument");

        Notifier relayed = ledger.relay(notifier);
        check(relayed.deliver("x") == 1 && "x".equals(notifier.lastMessage()), "A Java notifier returned by C++ still reaches the Java object");
        check(Checks.verifyNotifier(new JavaNotifier()) == 1, "A static operation passes a Java notifier to C++");

        JavaNotifier second = new JavaNotifier();
        check(ledger.broadcast(List.of(notifier, second), "all") == 6 && "all".equals(second.lastMessage()), "C++ calls every Java notifier of a list");
        List<Notifier> rotated = ledger.rotate(List.of(notifier, second));
        check(rotated.size() == 2 && rotated.get(0).deliver("one") == 3 && "one".equals(second.lastMessage()), "A list of Java notifiers returns from C++ in its new order");
        List<Ledger> branches = ledger.branches(List.of("north", "south"));
        check(branches.size() == 2 && branches.get(1).announce(notifier, "hi") == 9 && "south: hi".equals(notifier.lastMessage()), "A list of C++ ledgers reaches Java");
        check(Checks.verifyRoster(ledgers -> List.of(ledgers.get(1), ledgers.get(0))) == 1, "A Java implementation receives and returns a list of C++ ledgers");

        Desk reordered = ledger.reorder(new Desk(List.of(notifier, second), null, PolyGlueResult.failure(Decline.EXPIRED)));
        check(reordered.notifiers().get(0).deliver("two") == 3 && "two".equals(second.lastMessage()) && reordered.spare().size() == 2, "Lists of Java notifiers return from C++ inside a record and an optional");
        check(((PolyGlueResult.Success<List<Notifier>, Decline>) reordered.picked()).value().get(0).deliver("first") == 5 && "first".equals(notifier.lastMessage()), "A list of Java notifiers returns from C++ inside a result");
        Desk blocked = ledger.reorder(new Desk(List.of(), List.of(notifier), PolyGlueResult.success(List.of(second))));
        check(blocked.notifiers().isEmpty() && blocked.spare() == null && blocked.picked().equals(PolyGlueResult.failure(Decline.BLOCKED)), "An empty desk is blocked and keeps no spares");
        List<Seat> seats = ledger.seats(List.of(new Seat(notifier, "ana"), new Seat(second, "bo")));
        check(seats.size() == 3 && "bo".equals(seats.get(0).name()) && seats.get(0).notifier().deliver("seat") == 4 && "seat".equals(second.lastMessage()) && seats.get(2).notifier().deliver("x") == 1, "A list of records with Java and C++ notifiers crosses both ways");
        List<Snapshot> album = Bank.shared().album(new Snapshot("noon", PolyGlueData.copyOf(new byte[] {4, 5, 6}))).get(5, TimeUnit.SECONDS);
        check(album.size() == 2 && "noon copy".equals(album.get(1).label()) && Arrays.equals(album.get(0).photo().toByteArray(), new byte[] {4, 5, 6}) && Arrays.equals(album.get(1).photo().toByteArray(), new byte[] {5, 6}), "An async C++ operation takes and returns DataRef values inside records and lists");
        Seat lastSeat = Bank.shared().seat(List.of(new Seat(notifier, "ana"), new Seat(second, "bo"))).get(5, TimeUnit.SECONDS);
        check(lastSeat != null && "bo".equals(lastSeat.name()) && lastSeat.notifier().deliver("late") == 4 && "late".equals(second.lastMessage()), "Notifiers cross inside the list and optional of an async operation");
        Row row = ledger.row(new Row(seats, null));
        check("cpp".equals(row.seats().get(0).name()) && row.spare().size() == 3 && "bo".equals(row.spare().get(0).name()), "A list of records with notifiers crosses inside a record and an optional");
        Post seated = ledger.rotate(new Post.Staffed(second));
        Post staffed = ledger.rotate(seated);
        Post made = ledger.rotate(Post.Open.INSTANCE);
        check(seated instanceof Post.Seated seat && "cpp".equals(seat.value().name()) && staffed instanceof Post.Staffed staff && staff.value().deliver("post") == 4 && "post".equals(second.lastMessage()) && made instanceof Post.Staffed cpp && cpp.value().deliver("x") == 1, "Variant cases with Java and C++ notifiers cross both ways");
        Post spare = ledger.rotate(new Post.Crew(List.of(notifier, second)));
        Post crew = ledger.rotate(spare);
        Post alone = ledger.rotate(new Post.Spare(null));
        check(spare instanceof Post.Spare last && last.value().deliver("spare") == 5 && "spare".equals(second.lastMessage()) && crew instanceof Post.Crew members && members.value().size() == 2 && members.value().get(1).deliver("x") == 1, "Variant cases with an optional and a list of notifiers cross both ways");
        check(alone instanceof Post.Crew lone && lone.value().size() == 1 && ledger.rotate(new Post.Crew(List.of())).equals(new Post.Spare(null)), "Empty optional and list cases cross");
        Post tiers = ledger.rotate(new Post.Board(Map.of("front", notifier)));
        Post keyedPost = ledger.rotate(new Post.Tiers(List.of(List.of(notifier), List.of(second))));
        check(tiers instanceof Post.Tiers rows && rows.value().get(0).get(0).deliver("row") == 3 && "row".equals(notifier.lastMessage()) && keyedPost instanceof Post.Board keyed && keyed.value().size() == 2 && keyed.value().get("1").deliver("key") == 3 && "key".equals(second.lastMessage()), "Variant cases with a map and nested lists of references cross both ways");
        Post pickPost = ledger.rotate(new Post.Pick(PolyGlueResult.success(notifier)));
        Post latePost = ledger.rotate(new Post.Pick(PolyGlueResult.failure("late")));
        check(pickPost instanceof Post.Pick chosen && chosen.value() instanceof PolyGlueResult.Success<Notifier, String> chosenNotifier && chosenNotifier.value().deliver("pick") == 4 && "pick".equals(notifier.lastMessage()) && latePost instanceof Post.Pick late && late.value() instanceof PolyGlueResult.Failure<Notifier, String> lateResult && "late in C++".equals(lateResult.error()), "Variant cases with a result cross both ways");
        Post blobPost = ledger.rotate(new Post.Blob(PolyGlueData.copyOf(new byte[] {5, 6})));
        check(blobPost instanceof Post.Blob blob && Arrays.equals(blob.value().toByteArray(), new byte[] {5, 6}), "Variant cases with a DataRef cross both ways");
        List<List<Seat>> sections = ledger.sections(List.of(List.of(new Seat(notifier, "ana"), new Seat(second, "bo")), List.of()));
        check(sections.size() == 3 && sections.get(0).isEmpty() && "bo".equals(sections.get(1).get(1).name()) && sections.get(1).get(1).notifier().deliver("row") == 3 && sections.get(2).get(0).notifier().deliver("x") == 1, "Nested lists of records with Java and C++ notifiers cross both ways");
        Map<String, Notifier> channels = ledger.channels(Map.of("mail", notifier, "sms", second));
        check(channels.keySet().equals(Set.of("audit", "mail", "sms")) && channels.get("sms").deliver("text") == 4 && "text".equals(second.lastMessage()) && channels.get("audit").deliver("x") == 1, "A map with Java and C++ notifiers crosses both ways");
        check(Checks.verifyDispatcher(board -> new Board(Map.of("java", new JavaNotifier(), "audit", board.channels().get("audit")))) == 1, "A Java dispatcher receives a board of C++ notifiers and returns it with its own");
        check(Checks.verifyUsher(given -> new Row(List.of(new Seat(new JavaNotifier(), "java"), given.seats().get(0)), given.seats())) == 1, "A Java usher receives a row of C++ notifiers and returns it with its own");
        check(Checks.verifyClerk(desk -> new Desk(List.of(new JavaNotifier(), desk.notifiers().get(0)), desk.notifiers(), PolyGlueResult.success(desk.notifiers()))) == 1, "A Java clerk receives C++ notifiers and returns them with its own inside a record, an optional and a result");

        PolyGlueRuntimeError empty = error(() -> ledger.find(""));
        check(empty.getStatus() == PolyGlueStatus.ProviderFailed && "ledger.Ledger.find".equals(empty.getDetails().getOperation()) && "A member name is required".equals(empty.getDetails().getMessage()), "A C++ failure reaches Java with the operation and safe message it published");

        PolyGlueRuntimeError refused = error(() -> ledger.announce(new RefusingNotifier(), "hi"));
        check(refused.getStatus() == PolyGlueStatus.ProviderFailed && "ledger.Notifier.deliver".equals(refused.getDetails().getOperation()) && "The notifier refused".equals(refused.getDetails().getMessage()), "A Java failure crosses into C++ and comes back with its operation and message");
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
        Bank bank = Bank.shared();
        check(bank.total(40, 2).get(5, TimeUnit.SECONDS) == 42L, "An async C++ result completes the Java future");
        check(Arrays.equals(bank.develop(PolyGlueData.copyOf(new byte[] {1, 2, 3})).get(5, TimeUnit.SECONDS).toByteArray(), new byte[] {2, 3}), "An async C++ operation takes and returns a DataRef");
        List<Integer> steps = new CopyOnWriteArrayList<>();
        check(bank.count(4, (done, total) -> steps.add(done) && done < 3).get(5, TimeUnit.SECONDS) == 2 && steps.equals(List.of(1, 2, 3)), "C++ calls a Java callback from a worker thread until an async count completes");
        Progress pacing = bank.pacing(2).get(5, TimeUnit.SECONDS);
        check(pacing.invoke(1, 3) && !pacing.invoke(2, 3), "Java owns the progress callback an async C++ operation completes with");
        check("<file>".equals(bank.name(text -> "<" + text + ">", "file").get(5, TimeUnit.SECONDS)), "C++ calls a one-shot Java label once from a worker thread");
        check(bank.probe(3, null).get(5, TimeUnit.SECONDS) == -1 && bank.probe(3, (done, total) -> done != 2).get(5, TimeUnit.SECONDS) == 1, "An async C++ operation calls an optional Java callback from a worker thread");
        check("a!".equals(bank.stack(new Parcel("java", text -> text + "!", null)).get(5, TimeUnit.SECONDS)) && "z!".equals(bank.restack("z")), "C++ keeps a Java label inside a parcel an async operation passed");
        check("250 EUR".equals(Bank.convert(250, "EUR").get(5, TimeUnit.SECONDS)), "Java awaits a static async C++ operation");
        PolyGlueRuntimeError negative = error(Bank.convert(-1, "EUR"));
        check(negative.getStatus() == PolyGlueStatus.InvalidArgument && negative.getDetails() != null && "cents must not be negative".equals(negative.getDetails().getMessage()), "A failed static async operation keeps its status and message");
        PolyGlueRuntimeError refused = error(bank.fail());
        check(refused.getStatus() == PolyGlueStatus.ProviderFailed, "An async C++ failure fails the Java future with its status");
        check(refused.getDetails() != null && "The bank is offline".equals(refused.getDetails().getMessage()), "An async C++ failure carries its message to Java");

        check(!ServiceRegistry.contains(Clock.class) && JavaClock.created() == 0, "Nothing creates the named clock before a call reaches its slot");
        check(Checks.verifyClock() == 1, "The first C++ call creates the Java clock the IDL names and waits for its async answer");
        check(Checks.verifyClock() == 1 && JavaClock.created() == 1, "Later calls reach the same clock, which was created once");
        check(Checks.verifyAssign() == 1, "C++ awaits a Java async operation that takes a seat and returns notifiers");
        check("dusk mounted:89".equals(Checks.mounted()) && JavaClock.mounted().size() == 2 && Arrays.equals(JavaClock.mounted().get(1).toByteArray(), new byte[] {8, 9}), "An async Java implementation receives DataRef values inside records and lists and returns one inside an optional record");
        // A PolyGlueData is writable only while it is the sole owner of its bytes, so the write proves the glue released the owner the clock transferred inside its result.
        PolyGlueData freshPrint = JavaClock.freshPrint();
        freshPrint.write(new byte[] {1, 2});
        check(Arrays.equals(freshPrint.toByteArray(), new byte[] {1, 2}), "The glue keeps no owner of a DataRef an async Java implementation returns inside a record");
        check(Checks.ticked() == 1234L, "C++ awaits the publisher an async Java operation returns and reads its items in order");
        check("pacing,lineup,<file>,-1,2".equals(Checks.awaited()), "C++ owns the Java callbacks async Java operations complete with and lends them one-shot and optional C++ callbacks");
        check("1:12".equals(Checks.paced()), "A Java implementation calls the C++ callback of an async operation from another thread");
        check("67".equals(Checks.developed()) && Arrays.equals(JavaClock.developed().toByteArray(), new byte[] {5, 6}), "An async Java implementation keeps the DataRef it receives and returns a new one");
        ServiceRegistry.clear(Clock.class);
        check(status(Checks::verifyClock) == PolyGlueStatus.MissingService && JavaClock.created() == 1, "A cleared slot is not filled again");

        JavaClock clock = new JavaClock();
        check(Checks.delay(clock, Duration.ofMillis(2)).equals(Duration.ofMillis(2)), "C++ awaits an async operation of a Java clock passed as a reference");
        check(Checks.relay(clock).later(Duration.ofSeconds(1)).get(5, TimeUnit.SECONDS).equals(clock.now().plusSeconds(1)), "A Java clock returned by C++ still answers its async operations");

        // Cancelling the declared token cancels the call. The Java implementation reads the same token and completes as soon as it sees the request, and that late success never wins, in any round.
        Clock relayed = Checks.relay(clock);

        for (int round = 0; round < 2000; ++round) {
            JavaClock.resetIdling();
            CancellationSource idle = new CancellationSource();
            CompletableFuture<Boolean> idling = relayed.idle(idle.token());

            while (!JavaClock.idling()) {
                Thread.onSpinWait();
            }

            idle.cancel();
            check(error(idling).getStatus() == PolyGlueStatus.Cancelled, "Cancelling a declared token cancels the call to a Java implementation");

            while (!JavaClock.idled()) {
                Thread.onSpinWait();
            }
        }

        // An observer runs once at once and after every set, notify and clear of its slot, until it is closed.
        java.util.concurrent.atomic.AtomicInteger changes = new java.util.concurrent.atomic.AtomicInteger();
        polyglue.support.ServiceChanges observation = ServiceRegistry.observe(Triage.class, changes::incrementAndGet);
        check(changes.get() == 1, "Observing a slot runs the listener at once");
        ServiceRegistry.set(Triage.class, new JavaTriage());
        ServiceRegistry.notify(Triage.class);
        ServiceRegistry.clear(Triage.class);
        check(changes.get() == 4, "Set, notify and clear each signal the observer");
        observation.close();
        observation.close();
        ServiceRegistry.set(Triage.class, new JavaTriage());
        check(changes.get() == 4 && "seen rex".equals(ServiceRegistry.get(Triage.class).assess("rex", new CancellationSource().token())), "A closed observation receives no more signals");
        ServiceRegistry.clear(Triage.class);

        Vault vault = ServiceRegistry.get(Vault.class);
        PolyGlueRuntimeError sealed = error(vault::open);
        check(sealed.getStatus() == PolyGlueStatus.ProviderFailed && "ledger.Vault".equals(sealed.getDetails().getOperation()) && "create".equals(sealed.getDetails().getPhase()), "A failed creation names the service and the create phase");
        check(sealed.getDetails().getMessage().contains("Creating polyglue.example.ClosedVault for ledger.Vault failed: java.lang.IllegalStateException: The vault is sealed 🔒"), "A failed creation carries the constructor's message");
        PolyGlueRuntimeError retried = error(vault::open);
        check(retried.getStatus() == PolyGlueStatus.MissingService && retried.getDetails().getMessage().contains("A failed creation is not retried"), "A later call explains that the creation is not retried");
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
        Sharing sharing = Sharing.READ.or(Sharing.AUDIT);
        return new Member(id, name, avatar, age, 65535, 4294967295L, limit, Long.MIN_VALUE, (byte) -128, (short) -32768, Float.NaN, -0.0, Tier.FROZEN, sharing, LocalDate.of(1, 1, 1), seen, Duration.ofNanos(Long.MAX_VALUE), "ana", null, true);
    }

    private static PolyGlueRuntimeError error(Runnable call) {
        try {
            call.run();
        } catch (PolyGlueRuntimeError failure) {
            return failure;
        }

        throw new IllegalStateException("The call must fail");
    }

    // A weak reference never keeps its darkroom alive. C++ keeps one, a Java implementation receives and returns one, and every copy locks to null once the last owner is released.
    private static void verifyWeakReferences() throws InterruptedException, ExecutionException, TimeoutException {
        Darkroom room = Darkroom.create();
        Darkroom keeper = Darkroom.create();
        PolyGlueWeakRef<Darkroom> weak = Darkroom.weaken(room);
        check(!weak.isEmpty() && live(weak), "Java weakens a darkroom that C++ implements");
        keeper.remember(weak);
        check(live(keeper.recall()), "C++ keeps a weak reference Java passed and returns a copy");
        JavaRetoucher retoucher = new JavaRetoucher();
        check("live".equals(keeper.recognize(retoucher, weak)), "A Java implementation receives and returns a weak reference");

        // A sighting crosses with its target and optional backup, and C++ marks its name. C++ then hands it to the Java retoucher, which picks the backup and redirects the sighting to it.
        Darkroom other = Darkroom.create();
        room.keep(PolyGlueData.copyOf(new byte[] {1}));
        other.keep(PolyGlueData.copyOf(new byte[] {2}));
        PolyGlueWeakRef<Darkroom> backup = Darkroom.weaken(other);
        Sighting sighted = keeper.resight(new Sighting("door", weak, backup));
        check("door!".equals(sighted.name()) && keptBy(sighted.target()) == 1 && sighted.backup() != null && keptBy(sighted.backup()) == 2, "A weak reference crosses inside a record and an optional");
        check(keeper.resight(new Sighting("gate", weak, null)).backup() == null, "An absent optional weak reference crosses as null");
        Sighting relayed = keeper.relaySighting(retoucher, new Sighting("hall", weak, backup));
        check("hall redirected".equals(relayed.name()) && keptBy(relayed.target()) == 2 && relayed.backup() != null && keptBy(relayed.backup()) == 1, "A Java implementation receives and returns weak references inside values");

        // A list, a map and a result of weak references cross into C++ and into the Java retoucher, and every copy stays weak.
        List<PolyGlueWeakRef<Darkroom>> roster = keeper.roster(retoucher, List.of(weak, backup), Map.of("attic", weak, "barn", backup, "oak", backup));
        check(roster.stream().map(LedgerChecks::keptBy).collect(Collectors.toList()).equals(List.of(1, 2, 1, 1, 2)), "Lists, maps and results of weak references cross both ways");
        PolyGlueResult<PolyGlueWeakRef<Darkroom>, String> occupant = keeper.occupant(Map.of("attic", weak), "attic");
        check(occupant instanceof PolyGlueResult.Success<PolyGlueWeakRef<Darkroom>, String> found && keptBy(found.value()) == 1, "A result holds a weak reference");
        check(keeper.occupant(Map.of("attic", weak), "cellar") instanceof PolyGlueResult.Failure<PolyGlueWeakRef<Darkroom>, String> empty && "cellar is empty".equals(empty.error()), "A result fails without a weak reference");
        // A record carries weak references in a list, a map and a result, into C++ and into the Java retoucher.
        Crowd crowd = new Crowd(List.of(weak, backup), Map.of("attic", weak), PolyGlueResult.success(backup));
        List<Crowd> crowds = List.of(keeper.regroup(crowd), keeper.relayCrowd(retoucher, crowd));
        check(crowds.stream().allMatch(regrouped -> regrouped.members().stream().map(LedgerChecks::keptBy).collect(Collectors.toList()).equals(List.of(2, 1)) && keptBy(regrouped.rooms().get("attic")) == 1 && regrouped.lead() instanceof PolyGlueResult.Success<PolyGlueWeakRef<Darkroom>, String> lead && keptBy(lead.value()) == 2), "A record holds weak references in a list, a map and a result");
        // Weak references cross async operations directly and inside records, into C++ and into the async operation of the Java retoucher.
        Bank bank = Bank.create();
        PolyGlueWeakRef<Darkroom> noticed = bank.noticeLater(weak).get(5, TimeUnit.SECONDS);
        List<Crowd> later = List.of(bank.regroupLater(weak, crowd).get(5, TimeUnit.SECONDS), bank.relayLater(retoucher, weak, crowd).get(5, TimeUnit.SECONDS));
        // Weak references cross streams directly and inside records, from C++ and from the publishers of the Java retoucher through C++.
        List<PolyGlueWeakRef<Darkroom>> streamed = new ArrayList<>();
        List<Crowd> streamedCrowds = new ArrayList<>();

        for (Flow.Publisher<PolyGlueWeakRef<Darkroom>> publisher : List.of(bank.members(crowd), bank.relayMembers(retoucher, crowd))) {
            Collector<PolyGlueWeakRef<Darkroom>> collector = new Collector<PolyGlueWeakRef<Darkroom>>(Integer.MAX_VALUE);
            publisher.subscribe(collector);
            streamed.addAll(collector.await().items());
        }

        for (Flow.Publisher<Crowd> publisher : List.of(bank.crowds(crowd), bank.relayCrowds(retoucher, crowd))) {
            Collector<Crowd> collector = new Collector<Crowd>(Integer.MAX_VALUE);
            publisher.subscribe(collector);
            streamedCrowds.addAll(collector.await().items());
        }

        check(streamed.stream().map(LedgerChecks::keptBy).collect(Collectors.toList()).equals(List.of(1, 2, 1, 2)) && streamedCrowds.stream().map(item -> item.members().stream().map(LedgerChecks::keptBy).collect(Collectors.toList())).collect(Collectors.toList()).equals(List.of(List.of(1, 2), List.of(1, 2), List.of(2, 1))), "Weak references cross streams both ways");
        check(keptBy(noticed) == 1 && later.stream().allMatch(regrouped -> regrouped.members().stream().map(LedgerChecks::keptBy).collect(Collectors.toList()).equals(List.of(2, 1)) && keptBy(regrouped.rooms().get("attic")) == 1 && regrouped.lead() instanceof PolyGlueResult.Success<PolyGlueWeakRef<Darkroom>, String> lead && keptBy(lead.value()) == 1), "Weak references cross async operations both ways");

        other.release();
        check(keeper.roster(retoucher, List.of(weak, backup), Map.of()).stream().map(LedgerChecks::keptBy).collect(Collectors.toList()).equals(List.of(1, 1)), "A released darkroom drops out of the roster");
        room.release();
        check(roster.stream().noneMatch(LedgerChecks::live) && occupant instanceof PolyGlueResult.Success<PolyGlueWeakRef<Darkroom>, String> kept && !live(kept.value()), "Weak references in lists and results lock to null once the last owner is released");
        check(streamed.stream().noneMatch(LedgerChecks::live) && Stream.concat(Stream.concat(crowds.stream(), later.stream()), streamedCrowds.stream()).allMatch(regrouped -> regrouped.members().stream().noneMatch(LedgerChecks::live) && regrouped.rooms().values().stream().noneMatch(LedgerChecks::live)) && !live(noticed), "Weak references a record holds lock to null once the last owner is released");
        check(!live(weak) && !live(keeper.recall()) && !live(sighted.target()) && !live(relayed.target()), "Every weak copy locks to null once the last owner is released");
        check(!live(retoucher.noticed()) && "gone".equals(keeper.recognize(retoucher, weak)), "A weak reference a Java implementation kept locks to null too");
        check(status(() -> PolyGlueWeakRef.weaken(new JavaRetoucher(), owner -> null)) == PolyGlueStatus.InvalidArgument, "A Java implementation has no native owner to weaken");
    }

    // Locks a weak darkroom and reads the first byte of the photo it keeps, which tells the darkrooms apart, releasing the strong reference at once.
    private static int keptBy(PolyGlueWeakRef<Darkroom> weak) {
        Darkroom locked = weak.lock();

        if (locked == null) {
            return -1;
        }

        byte first = locked.kept().toByteArray()[0];
        locked.release();
        return first;
    }

    // Locks a weak darkroom and releases the strong reference at once, so the check never keeps the darkroom alive.
    private static boolean live(PolyGlueWeakRef<Darkroom> weak) {
        Darkroom locked = weak.lock();

        if (locked == null) {
            return false;
        }

        locked.release();
        return true;
    }

    private static PolyGlueStatus status(Runnable call) {
        try {
            call.run();
            return PolyGlueStatus.Ok;
        } catch (PolyGlueRuntimeError error) {
            return error.getStatus();
        }
    }

    private static PolyGlueRuntimeError error(CompletableFuture<?> future) throws InterruptedException, TimeoutException {
        try {
            future.get(5, TimeUnit.SECONDS);
        } catch (ExecutionException error) {
            if (error.getCause() instanceof PolyGlueRuntimeError failure) {
                return failure;
            }
        }

        throw new IllegalStateException("Expected a PolyGlue failure");
    }

    private static void check(boolean condition, String message) {
        if (!condition) {
            throw new IllegalStateException(message);
        }
    }

    // Counts the characters of each message so C++ can check the answer.
    // The notifier refuses every message, so its failure crosses into C++ and back to the Java caller.
    private static class JavaVisitor implements Visitor {
        private final String storedNickname;

        JavaVisitor(String nickname) {
            storedNickname = nickname;
        }

        @Override
        public String nickname() {
            return storedNickname;
        }
    }

    private static final class JavaVolunteer extends JavaVisitor implements Volunteer {
        JavaVolunteer(String nickname) {
            super(nickname);
        }

        @Override
        public int hours() {
            return 6;
        }

        @Override
        public String nickname(boolean formal) {
            return formal ? "volunteer " + nickname() : nickname();
        }
    }

    private static final class JavaTriage implements Triage {
        @Override
        public String assess(String name, CancellationToken cancellation) {
            return (cancellation.isCancelled() ? "late " : "seen ") + name;
        }
    }

    private static final class JavaSorter implements Sorter {
        // The parcel the last wrap call kept, whose C++ label works after that call.
        private volatile Parcel wrapped;

        @Override
        public int sort(int count, Progress progress) {
            int done = 0;

            while (done < count && progress.invoke(done + 1, count)) {
                ++done;
            }

            return done;
        }

        @Override
        public String name(Label label, String text) {
            return label.invoke(text);
        }

        // Asks the C++ lambda for a notifier and delivers through it.
        @Override
        public int hire(Make make) {
            return make.invoke("audit").deliver("hired");
        }

        // Returns a label that C++ owns after this call.
        @Override
        public Label tagger(String prefix) {
            return text -> prefix + text;
        }

        // Names the text with the optional C++ label, or keeps it without one.
        @Override
        public String relabel(String text, Label label) {
            return label == null ? text : label.invoke(text);
        }

        // Hands the C++ survey a Java progress lambda that accepts odd steps.
        @Override
        public int survey(int count, Survey survey) {
            return survey.invoke(count, (done, total) -> done % 2 == 1);
        }

        // Asks the C++ brand for a label and names one text with it.
        @Override
        public String brand(Brand brand) {
            return brand.invoke("<").invoke("x");
        }

        // Returns a parcel of Java labels that C++ owns after this call.
        @Override
        public Parcel parcel(String prefix) {
            return new Parcel("java", text -> prefix + text, text -> text + "?");
        }

        // Keeps the parcel, so its C++ label works after this call.
        @Override
        public String wrap(Parcel parcel) {
            wrapped = parcel;
            return parcel.label().invoke("w");
        }

        @Override
        public String rewrap(String text) {
            return wrapped == null ? "" : wrapped.label().invoke(text);
        }

        @Override
        public List<Label> labels(List<String> prefixes) {
            return prefixes.stream().<Label>map(prefix -> text -> prefix + text).toList();
        }

        @Override
        public PolyGlueResult<Label, Decline> attempt(String prefix) {
            return prefix.isEmpty() ? PolyGlueResult.failure(Decline.EXPIRED) : PolyGlueResult.success(text -> prefix + text);
        }

        // Returns a tag of a Java label that C++ owns after this call.
        @Override
        public Tag tagOf(String prefix) {
            return new Tag.Named(text -> prefix + text);
        }

        @Override
        public String tag(Tag tag) {
            return tag instanceof Tag.Named named ? named.value().invoke("t") : "";
        }

        @Override
        public Map<String, Label> boards(List<String> prefixes) {
            Map<String, Label> boards = new HashMap<>();

            for (String prefix : prefixes) {
                boards.put(prefix, text -> prefix + text);
            }

            return boards;
        }

        @Override
        public String board(Map<String, Label> labels) {
            return new TreeMap<>(labels).values().stream().map(label -> label.invoke("k")).collect(Collectors.joining());
        }
    }

    private static final class JavaCashier implements Cashier {
        @Override
        public PolyGlueResult<Long, Decline> charge(Payment payment) {
            if (payment instanceof Payment.Points points) {
                return PolyGlueResult.success(points.value());
            }

            return PolyGlueResult.failure(Decline.EXPIRED);
        }

        @Override
        public PolyGlueResult<Void, String> refund(int id) {
            return id < 0 ? PolyGlueResult.failure("no such charge") : PolyGlueResult.success(null);
        }

        // The cashier keeps the verdict but records why the charge is not done as the pending outcome.
        @Override
        public Verdict judge(Verdict verdict, PolyGlueResult<Void, String> done) {
            return new Verdict(verdict.points(), verdict.note(), verdict.history(), done);
        }
    }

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
}
