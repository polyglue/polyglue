"""C++ drives the fixture cases through the Python transport in the service slot. Each fetch runs on this event loop, which the C++ check never blocks."""

import asyncio
import sys

from polyglue_support.services import ServiceRegistry
from python_http_transport import PythonHttpTransport
from transport.http_request import HttpRequest
from transport.http_transport import HttpTransport
from transport.transport_fixture import TransportFixture


class TransportCheck:
    @staticmethod
    async def run(port: int) -> None:
        transport = PythonHttpTransport()
        ServiceRegistry.set(HttpTransport, transport)
        cases = await TransportFixture.verify(port)

        # The C++ transport that takes the slot answers while a Python fetch is in flight, and the fetch still ends with its reply.
        await TransportFixture.replace_during_fetch(port)
        replaced = await TransportFixture.fetch_text("replacement")
        await transport.fetch(HttpRequest(url=f"http://127.0.0.1:{port}/release", method="GET", headers=[]), None)
        held = await TransportFixture.finish_fetch()

        if replaced != "replacement" or held != "held":
            raise SystemExit(f"Python transport replacement failed: {replaced}, {held}")

        print(f"Python HTTP transport passed: {cases}")


if __name__ == "__main__":
    asyncio.run(TransportCheck.run(int(sys.argv[1])))
