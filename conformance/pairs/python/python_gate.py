import asyncio


# Lets one waiting coroutine continue for each opening. An opening can come first and from any thread. It belongs to the loop that creates it.
class PythonGate:
    def __init__(self) -> None:
        self.loop = asyncio.get_running_loop()
        self.openings = asyncio.Semaphore(0)

    def open(self) -> None:
        self.loop.call_soon_threadsafe(self.openings.release)

    async def passed(self) -> None:
        await self.openings.acquire()
