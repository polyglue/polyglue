import asyncio
from collections.abc import AsyncIterator, Sequence

from pairs.buyer_page import BuyerPage
from pairs.counter import Counter
from pairs.flow_partner import FlowPartner
from pairs.level import Level
from pairs.step import Step
from polyglue_support.failure import Failure
from polyglue_support.success import Success
from python_counter import PythonCounter
from python_gate import PythonGate
from python_model_partner import PythonModelPartner


# The partner that Python implements for async operations and streams. Its coroutines and generators run on the event loop of the host.
class PythonFlowPartner(FlowPartner):
    def __init__(self) -> None:
        self.models = PythonModelPartner()
        self.gate = PythonGate()
        self.produced = 0
        self.running = False
        self.stopping = False
        self.streaming = False

    async def answer_count(self, value: int) -> int:
        await asyncio.sleep(0.001)
        return value + 1

    async def answer_names(self, value: Sequence[str]) -> Sequence[str]:
        await asyncio.sleep(0.001)
        return self.models.next_names(value)

    async def answer_page(self, value: BuyerPage) -> BuyerPage:
        await asyncio.sleep(0.001)
        return self.models.next_page(value)

    async def answer_note(self, value: str | None) -> str | None:
        await asyncio.sleep(0.001)
        return self.models.next_note(value)

    async def answer_outcome(self, value: Success[str] | Failure[Level]) -> Success[str] | Failure[Level]:
        await asyncio.sleep(0.001)
        return self.models.next_outcome(value)

    async def answer_counter(self, label: str) -> Counter:
        await asyncio.sleep(0.001)
        return PythonCounter(label, 0)

    async def answer_step(self, amount: int) -> Step:
        await asyncio.sleep(0.001)
        return lambda value: value + amount

    async def answer_nothing(self) -> None:
        await asyncio.sleep(0.001)

    async def call_from_thread(self, step: Step, value: int) -> int:
        return await asyncio.to_thread(step, value)

    async def answer_at_once(self, value: int) -> int:
        return value

    async def answer_when_open(self, value: int) -> int:
        await self.gate.passed()
        return value

    def open(self) -> None:
        self.gate.open()

    async def fail(self) -> int:
        await asyncio.sleep(0.001)
        raise RuntimeError("The Python partner fails")

    async def run_endlessly(self) -> int:
        self.stopping = False
        self.running = True

        while not self.stopping:
            await asyncio.sleep(0.001)

        self.running = False
        return 0

    def stop(self) -> None:
        self.stopping = True

    def is_running(self) -> bool:
        return self.running

    async def stream_numbers(self, count: int) -> AsyncIterator[int]:
        for number in range(count):
            yield number

    def stream_endlessly(self) -> AsyncIterator[int]:
        self.produced = 0
        self.streaming = True
        return self.endless_numbers()

    def is_streaming(self) -> bool:
        return self.streaming

    def produced_count(self) -> int:
        return self.produced

    async def stream_and_fail(self) -> AsyncIterator[int]:
        yield 0
        yield 1
        raise RuntimeError("The Python partner fails")

    async def endless_numbers(self) -> AsyncIterator[int]:
        try:
            while True:
                yield self.produced
                self.produced += 1
        finally:
            self.streaming = False
