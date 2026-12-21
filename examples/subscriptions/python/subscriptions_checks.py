from subscriptions.api import BatteryMonitor


# The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all.
class SubscriptionsChecks:
    @staticmethod
    def require(condition: bool, message: str) -> None:
        if not condition:
            raise AssertionError(message)

    @staticmethod
    def run() -> None:
        monitor = BatteryMonitor.create()
        first: list[int] = []
        second: list[int] = []
        monitor.set_listener(first.append)
        SubscriptionsChecks.require(monitor.report(10) == 1, "The slot reaches the first listener")
        monitor.set_listener(second.append)
        SubscriptionsChecks.require(monitor.report(20) == 1, "The slot reaches only the second listener")
        SubscriptionsChecks.require(first == [10] and second == [20], "Each listener received its level")
        monitor.set_listener(None)
        monitor.set_listener(None)
        SubscriptionsChecks.require(monitor.report(30) == 0, "A cleared slot reaches nobody")

        alpha: list[int] = []
        beta: list[int] = []
        one = monitor.subscribe(alpha.append)
        two = monitor.subscribe(beta.append)
        SubscriptionsChecks.require(monitor.report(40) == 2, "Both subscriptions receive a level")
        one.cancel()
        one.cancel()
        SubscriptionsChecks.require(not one.active() and two.active(), "Cancelling one subscription leaves the other")
        SubscriptionsChecks.require(monitor.report(50) == 1, "Only the active subscription receives a level")
        SubscriptionsChecks.require(alpha == [40] and beta == [40, 50], "Each subscription received its levels")

        monitor.close()
        SubscriptionsChecks.require(not two.active(), "Closing the monitor ends its subscriptions")
        SubscriptionsChecks.require(monitor.report(60) == 0 and beta == [40, 50], "A closed monitor reaches nobody")
        print("Python listeners and subscriptions passed")
