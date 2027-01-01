import asyncio
import threading
from collections.abc import Coroutine


# Runs an event loop on a thread of its own, where the async operations of the Python partners run.
class PythonLoop:
    def __init__(self) -> None:
        self.loop = asyncio.new_event_loop()
        threading.Thread(target=self.loop.run_forever, daemon=True).start()

    # Runs the coroutine on the loop and waits for its result on the calling thread.
    def run[T](self, coroutine: Coroutine[object, object, T]) -> T:
        return asyncio.run_coroutine_threadsafe(coroutine, self.loop).result()
