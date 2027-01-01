import asyncio

from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus
from subscriptions.battery_monitor import BatteryMonitor
from subscriptions.level_auditor import LevelAuditor
from subscriptions.level_check import LevelCheck
from subscriptions.level_feed import LevelFeed
from subscriptions.level_listener import LevelListener
from subscriptions.level_mark import LevelMark
from subscriptions.level_meter import LevelMeter
from subscriptions.level_rule import LevelRule
from subscriptions.level_unit import LevelUnit


# Answers only after a pause, or refuses, and notes whether a level arrived while it was still busy with another.
class SlowListener(LevelListener):
    def __init__(self, refuses: bool = False) -> None:
        self.refuses = refuses
        self.levels: list[int] = []
        self.busy = False
        self.overlapped = False

    async def receive(self, level: int) -> None:
        self.overlapped = self.overlapped or self.busy
        self.busy = True
        await asyncio.sleep(0.002)
        self.levels.append(level)
        self.busy = False

        if self.refuses:
            raise ValueError("The listener is full")


# Finds a check right when it accepts the first level and refuses the second.
class LimitAuditor(LevelAuditor):
    async def audit(self, check: LevelCheck) -> bool:
        return await check(1) and not await check(2)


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
        asyncio.run(SubscriptionsChecks.deliver_every_level())
        asyncio.run(SubscriptionsChecks.measure_in_order())
        asyncio.run(SubscriptionsChecks.ask_every_check())
        SubscriptionsChecks.refuse_without_a_loop()
        print("Python listeners and subscriptions passed")

    # The feed waits for every listener before the next level, so none is lost, repeated or delivered twice at once.
    @staticmethod
    async def deliver_every_level() -> None:
        feed = LevelFeed.create(8)
        slot = SlowListener()
        other = SlowListener()
        await feed.set_listener(slot)
        subscription = await feed.subscribe(other)

        counts = await asyncio.gather(feed.publish(1), feed.publish(2), feed.publish(3))
        SubscriptionsChecks.require(counts == [2, 2, 2], "Every level reaches both listeners")
        SubscriptionsChecks.require(slot.levels == [1, 2, 3] and other.levels == [1, 2, 3], "Every listener receives every level in order")
        SubscriptionsChecks.require(not slot.overlapped and not other.overlapped, "A listener has one level at a time")

        refusing = SlowListener(refuses=True)
        await feed.set_listener(refusing)
        status = None

        try:
            await feed.publish(4)
        except PolyGlueError as error:
            status = error.status

        SubscriptionsChecks.require(status == PolyGlueStatus.PROVIDER_FAILED, "The publisher hears about a listener that failed")
        SubscriptionsChecks.require(refusing.levels == [4] and other.levels[-1] == 4, "The other listeners still receive the level")

        await feed.set_listener(None)
        await subscription.cancel()
        await subscription.cancel()
        SubscriptionsChecks.require(not subscription.active() and await feed.publish(5) == 0, "Nobody listens any more")
        SubscriptionsChecks.require(len(slot.levels) == 3, "A replaced listener receives nothing more")
        await feed.close()

    # The meter asks a function about the next level only after the answer to the one before it.
    @staticmethod
    async def measure_in_order() -> None:
        listener = SlowListener()

        async def check(level: int) -> bool:
            await listener.receive(level)
            return level <= 3

        async def offline(level: int) -> bool:
            raise ValueError("The sensor is offline")

        safe = await LevelMeter.create().measure(5, check)
        SubscriptionsChecks.require(safe == 3, "The meter counts the safe levels")
        SubscriptionsChecks.require(listener.levels == [1, 2, 3, 4, 5] and not listener.overlapped, "The meter waits for each answer")
        status = None

        try:
            await LevelMeter.create().measure(1, offline)
        except PolyGlueError as error:
            status = error.status

        SubscriptionsChecks.require(status == PolyGlueStatus.PROVIDER_FAILED, "The caller hears about a check that failed")

    # Every place that holds a check asks it, and Python asks the ones that C++ hands over.
    @staticmethod
    async def ask_every_check() -> None:
        SubscriptionsChecks.require(LevelUnit.PERCENT == "%" and LevelUnit.MILLI_VOLT == 'mV "raw"' and LevelMark.UNKNOWN == -1 and LevelMark.PERCENT == -100, "A name holds plain values")
        SubscriptionsChecks.require(LevelMark.STRICT and LevelMark.LOWEST == -(1 << 63) and LevelAuditor.FIRST_LEVEL == 1 and LevelMeter.LAST_LEVEL == 100, "Every interface can hold constants")
        meter = LevelMeter.create()

        async def safe(level: int) -> bool:
            await asyncio.sleep(0.002)
            return True

        async def unsafe(level: int) -> bool:
            return False

        async def note(level: int, unit: str) -> str:
            return f"{level}{unit}"

        meter.begin(1, safe)
        SubscriptionsChecks.require(await meter.outcome(), "The check of an ended call still answers")
        meter.keep(safe)
        SubscriptionsChecks.require(await meter.recheck(1), "The meter keeps the check")
        meter.keep(None)
        SubscriptionsChecks.require(not await meter.recheck(1), "The meter dropped the check")
        SubscriptionsChecks.require(await meter.annotate(7, note) == "7%", "The callback writes a note")

        limit = meter.limit(2)
        SubscriptionsChecks.require(await limit(2) and not await limit(3), "Python asks a returned check")
        SubscriptionsChecks.require(await meter.measure(5, limit) == 2, "A returned check crosses back")
        SubscriptionsChecks.require(await meter.apply(LevelRule("backup", unsafe, safe)), "A rule asks its backup")
        SubscriptionsChecks.require(not await meter.apply(LevelRule("strict", unsafe, None)), "A rule works without a backup")
        SubscriptionsChecks.require(await meter.tally([safe, unsafe, limit]) == 2, "A list holds checks")
        SubscriptionsChecks.require(await meter.inspect(LimitAuditor(), 1), "An implementation asks the check it receives")

        async def exchange(auditor: LevelAuditor, check: LevelCheck) -> LevelCheck:
            first = await auditor.audit(check)

            async def answer(level: int) -> bool:
                return first and level == 2

            return answer

        SubscriptionsChecks.require(await meter.exchange(exchange), "An async callback receives and returns references")

    # An async function needs the event loop that runs it, so passing one outside a loop fails with a clear error.
    @staticmethod
    def refuse_without_a_loop() -> None:
        async def check(level: int) -> bool:
            return True

        status = None

        try:
            LevelMeter.create().keep(check)
        except PolyGlueError as error:
            status = error.status

        SubscriptionsChecks.require(status == PolyGlueStatus.INVALID_STATE, "An async function needs a running loop")
