import asyncio
import threading
from collections.abc import Awaitable, Callable

from pairs.api import Buyer, BuyerPage, FlowPartner, Level
from polyglue_support.cancellation_source import CancellationSource
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus
from polyglue_support.success import Success
from python_model_partner import PythonModelPartner
from python_recorder import PythonRecorder


# Awaits the operations and reads the streams of a partner from Python and records each passed case.
class PythonFlowConsumer:
    def __init__(self, partner: FlowPartner, provider: str) -> None:
        self.partner = partner
        self.recorder = PythonRecorder(provider)

    async def verify(self) -> None:
        await self.verify_categories()
        await self.verify_thread()
        await self.verify_completion()
        await self.verify_cancellation()
        await self.verify_ends()
        await self.verify_demand()

    async def verify_categories(self) -> None:
        partner = self.partner
        rules = PythonModelPartner()
        names = ("a", "b")
        page = BuyerPage((Buyer("a", Level.LOW),), 41)
        outcome = Success("fine")
        values = await partner.answer_count(5) == 6 and await partner.answer_names(names) == rules.next_names(names) and await partner.answer_page(page) == rules.next_page(page)
        wrapped = await partner.answer_note(None) == "found" and await partner.answer_note("found") is None and await partner.answer_outcome(outcome) == rules.next_outcome(outcome)
        counter = await partner.answer_counter("late")
        step = await partner.answer_step(30)
        nothing = await partner.answer_nothing()
        self.require_async(values and wrapped and counter.add(6) == 6 and step(3) == 33 and nothing is None, "every-return-category")

    async def verify_thread(self) -> None:
        threads: list[int] = []

        def step(value: int) -> int:
            threads.append(threading.get_ident())
            return value + 10

        answer = await self.partner.call_from_thread(step, 8)
        self.recorder.require(answer == 18 and len(threads) == 1 and threads[0] != threading.get_ident(), "callbacks.callback.thread-affinity", "callback-and-stream")

    async def verify_completion(self) -> None:
        self.require_async(await self.partner.answer_at_once(7) == 7, "inline-completion")
        delayed = asyncio.create_task(self.partner.answer_when_open(8))
        await asyncio.sleep(0.02)
        early = delayed.done()
        self.partner.open()
        self.require_async(not early and await delayed == 8, "delayed-completion")
        self.require_async(await self.failure(self.partner.fail()) == PolyGlueStatus.PROVIDER_FAILED, "error")

    async def verify_cancellation(self) -> None:
        first = CancellationSource()
        call = asyncio.create_task(self.partner.run_endlessly(first.token()))
        started = await self.becomes(self.partner.is_running)
        call.cancel()
        await asyncio.wait((call,))
        first.cancel()
        cancelled = started and call.cancelled() and await self.becomes(lambda: not self.partner.is_running())
        second = CancellationSource()
        endless = asyncio.create_task(self.failure(self.partner.run_endlessly(second.token())))
        started = await self.becomes(self.partner.is_running)
        second.cancel()
        self.require_async(cancelled and started and await endless == PolyGlueStatus.CANCELLED and await self.becomes(lambda: not self.partner.is_running()), "cancellation")

    async def verify_ends(self) -> None:
        numbers = [number async for number in self.partner.stream_numbers(100)]
        self.require_stream(numbers == list(range(100)), "ordering")
        items: list[int] = []
        status = await self.failure(self.collect(items))
        self.require_stream(items == [0, 1][: len(items)] and status == PolyGlueStatus.PROVIDER_FAILED, "terminal-state")

    # The stream asks for one number at a time, so the partner can be at most two numbers ahead of a slow reader.
    async def verify_demand(self) -> None:
        items: list[int] = []
        close = True

        async with self.partner.stream_endlessly() as numbers:
            while len(items) < 6:
                items.append(await anext(numbers))
                await asyncio.sleep(0.03)
                close = close and self.partner.produced_count() <= len(items) + 2

            streamed = self.partner.is_streaming()

        self.require_stream(close, "backpressure")
        self.require_stream(items == list(range(6)), "slow-consumer")
        self.require_stream(streamed and await self.becomes(lambda: not self.partner.is_streaming()), "cancellation")

    async def collect(self, items: list[int]) -> None:
        async for item in self.partner.stream_and_fail():
            items.append(item)

    # Waits up to ten seconds until the condition holds.
    @staticmethod
    async def becomes(condition: Callable[[], bool]) -> bool:
        for _ in range(10_000):
            if condition():
                return True

            await asyncio.sleep(0.001)

        return False

    @staticmethod
    async def failure(operation: Awaitable[object]) -> PolyGlueStatus:
        try:
            await operation
        except PolyGlueError as error:
            return error.status

        return PolyGlueStatus.OK

    def require_async(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"async.async.{name}", "async")

    def require_stream(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"streams.stream.{name}", "callback-and-stream")
