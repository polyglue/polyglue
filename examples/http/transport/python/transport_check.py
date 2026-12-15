"""C++ drives the fixture cases through the Python transport in the service slot. Each fetch runs on this event loop, which the C++ check never blocks."""

import asyncio
import sys

from polyglue_support.services import ServiceRegistry
from python_http_transport import PythonHttpTransport
from transport.api import HttpTransport, TransportFixture


class TransportCheck:
    @staticmethod
    async def run(port: int) -> None:
        ServiceRegistry.set(HttpTransport, PythonHttpTransport())
        cases = await TransportFixture.verify(port)
        ServiceRegistry.clear(HttpTransport)
        print(f"Python HTTP transport passed: {cases}")


if __name__ == "__main__":
    asyncio.run(TransportCheck.run(int(sys.argv[1])))
