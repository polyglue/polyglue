package polyglue.example;

import java.util.ArrayList;
import java.util.List;
import sample.subscriptions.BatteryMonitor;
import sample.subscriptions.BatterySubscription;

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
        System.out.println("Java listeners and subscriptions passed");
    }

    private static void require(boolean condition, String message) {
        if (!condition) {
            throw new AssertionError(message);
        }
    }
}
