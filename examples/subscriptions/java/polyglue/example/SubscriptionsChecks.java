package polyglue.example;

import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;
import java.util.concurrent.CopyOnWriteArrayList;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import sample.subscriptions.BatteryMonitor;
import sample.subscriptions.BatterySubscription;
import sample.subscriptions.LevelAuditor;
import sample.subscriptions.LevelCheck;
import sample.subscriptions.LevelFeed;
import sample.subscriptions.LevelMark;
import sample.subscriptions.LevelMeter;
import sample.subscriptions.LevelRule;
import sample.subscriptions.LevelSubscription;
import sample.subscriptions.LevelUnit;

// The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all.
public final class SubscriptionsChecks {
    private SubscriptionsChecks() {}

    public static void verify() {
        BatteryMonitor monitor = BatteryMonitor.create();
        List<Integer> first = new ArrayList<>();
        List<Integer> second = new ArrayList<>();
        monitor.setListener(first::add);
        require(monitor.report(10) == 1, "The slot reaches the first listener");
        monitor.setListener(second::add);
        require(monitor.report(20) == 1, "The slot reaches only the second listener");
        require(first.equals(List.of(10)) && second.equals(List.of(20)), "Each listener received its level");
        monitor.setListener(null);
        monitor.setListener(null);
        require(monitor.report(30) == 0, "A cleared slot reaches nobody");

        List<Integer> alpha = new ArrayList<>();
        List<Integer> beta = new ArrayList<>();
        BatterySubscription one = monitor.subscribe(alpha::add);
        BatterySubscription two = monitor.subscribe(beta::add);
        require(monitor.report(40) == 2, "Both subscriptions receive a level");
        one.cancel();
        one.cancel();
        require(!one.active() && two.active(), "Cancelling one subscription leaves the other");
        require(monitor.report(50) == 1, "Only the active subscription receives a level");
        require(alpha.equals(List.of(40)) && beta.equals(List.of(40, 50)), "Each subscription received its levels");

        monitor.close();
        require(!two.active(), "Closing the monitor ends its subscriptions");
        require(monitor.report(60) == 0 && beta.equals(List.of(40, 50)), "A closed monitor reaches nobody");
        deliverEveryLevel();
        measureInOrder();
        askEveryCheck();
        System.out.println("Java listeners and subscriptions passed");
    }

    // The feed waits for every listener before the next level, so none is lost, repeated or delivered twice at once.
    private static void deliverEveryLevel() {
        LevelFeed feed = LevelFeed.create(8);
        SlowListener slot = new SlowListener(false);
        SlowListener other = new SlowListener(false);
        feed.setListener(slot).join();
        LevelSubscription subscription = feed.subscribe(other).join();

        CompletableFuture<Integer> first = feed.publish(1);
        CompletableFuture<Integer> second = feed.publish(2);
        CompletableFuture<Integer> third = feed.publish(3);
        require(first.join() == 2 && second.join() == 2 && third.join() == 2, "Every level reaches both listeners");
        require(slot.levels.equals(List.of(1, 2, 3)) && other.levels.equals(List.of(1, 2, 3)), "Every listener receives every level in order");
        require(!slot.overlapped.get() && !other.overlapped.get(), "A listener has one level at a time");

        SlowListener refusing = new SlowListener(true);
        feed.setListener(refusing).join();
        PolyGlueStatus status = PolyGlueStatus.Ok;

        try {
            feed.publish(4).join();
        } catch (CompletionException error) {
            status = error.getCause() instanceof PolyGlueRuntimeError failure ? failure.getStatus() : PolyGlueStatus.Ok;
        }

        require(status == PolyGlueStatus.ProviderFailed, "The publisher hears about a listener that failed");
        require(refusing.levels.equals(List.of(4)) && other.levels.get(3) == 4, "The other listeners still receive the level");

        feed.setListener(null).join();
        subscription.cancel().join();
        subscription.cancel().join();
        require(!subscription.active() && feed.publish(5).join() == 0, "Nobody listens any more");
        require(slot.levels.size() == 3, "A replaced listener receives nothing more");
        feed.close().join();
    }

    // The meter asks about the next level only after the future of the one before it completed.
    private static void measureInOrder() {
        List<Integer> asked = new CopyOnWriteArrayList<>();
        List<CompletableFuture<Boolean>> waiting = new CopyOnWriteArrayList<>();
        CompletableFuture<Integer> measured = LevelMeter.create().measure(3, level -> {
            asked.add(level);
            CompletableFuture<Boolean> answer = new CompletableFuture<>();
            waiting.add(answer);
            return answer;
        });

        for (int level = 1; level <= 3; level++) {
            require(asked.size() == level && asked.get(level - 1) == level, "The meter waits for each answer");
            waiting.get(level - 1).complete(level < 3);
        }

        require(measured.join() == 2, "The meter counts the safe levels");

        PolyGlueStatus status = PolyGlueStatus.Ok;

        try {
            LevelMeter.create().measure(1, level -> CompletableFuture.failedFuture(new IllegalStateException("The sensor is offline"))).join();
        } catch (CompletionException error) {
            status = error.getCause() instanceof PolyGlueRuntimeError failure ? failure.getStatus() : PolyGlueStatus.Ok;
        }

        require(status == PolyGlueStatus.ProviderFailed, "The caller hears about a check that failed");
    }

    // Every place that holds a check asks it, and Java asks the ones that C++ hands over.
    private static void askEveryCheck() {
        require(LevelUnit.PERCENT.equals("%") && LevelUnit.MILLI_VOLT.equals("mV \"raw\"") && LevelMark.UNKNOWN == -1 && LevelMark.PERCENT == -100L, "A name holds plain values");
        require(LevelMark.LOWEST == Long.MIN_VALUE && LevelMark.STEP == 0.1f && LevelMark.STRICT && LevelAuditor.FIRST_LEVEL == 1 && LevelMeter.LAST_LEVEL == 100, "Every interface can hold constants");
        LevelMeter meter = LevelMeter.create();
        LevelCheck safe = level -> CompletableFuture.completedFuture(true);
        LevelCheck unsafe = level -> CompletableFuture.completedFuture(false);
        CompletableFuture<Boolean> later = new CompletableFuture<>();
        meter.begin(1, level -> later);
        CompletableFuture<Boolean> outcome = meter.outcome();
        require(!outcome.isDone(), "The answer arrives after the call");
        later.complete(true);
        require(outcome.join(), "The check of an ended call still answers");
        meter.keep(safe);
        require(meter.recheck(1).join(), "The meter keeps the check");
        meter.keep(null);
        require(!meter.recheck(1).join(), "The meter dropped the check");
        require(meter.annotate(7, (level, unit) -> CompletableFuture.completedFuture(level + unit)).join().equals("7%"), "A Java callback answers later");

        LevelCheck limit = meter.limit(2);
        require(limit.invoke(2).join() && !limit.invoke(3).join(), "Java asks a returned check");
        require(meter.measure(5, limit).join() == 2, "A returned check crosses back");
        require(meter.apply(new LevelRule("backup", unsafe, safe)).join() && !meter.apply(new LevelRule("strict", unsafe, null)).join(), "A rule holds its checks");
        require(meter.tally(List.of(safe, unsafe, limit)).join() == 2, "A list holds checks");
        // The auditor finds a check right when it accepts the first level and refuses the second.
        require(meter.inspect(check -> check.invoke(1).thenCombine(check.invoke(2), (first, second) -> first && !second), 1).join(), "An implementation asks the check it receives");
        require(meter.exchange((auditor, check) -> auditor.audit(check).thenApply(first -> level -> CompletableFuture.completedFuture(first && level == 2))).join(), "An async callback receives and returns references");
    }

    private static void require(boolean condition, String message) {
        if (!condition) {
            throw new AssertionError(message);
        }
    }
}
