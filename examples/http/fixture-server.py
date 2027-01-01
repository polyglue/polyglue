"""A local HTTP/1.1 fixture server for the HTTP client sample. It prints its port and serves fixed routes until it is stopped."""

import asyncio
import sys


class FixtureServer:
    def __init__(self) -> None:
        self.routes = {"/hello": self.hello, "/delay": self.delay, "/chunks": self.chunks, "/cookies": self.cookies, "/empty": self.empty, "/echo": self.echo, "/missing": self.missing, "/disconnect": self.disconnect, "/stall": self.stall, "/hold": self.hold, "/held": self.held, "/release": self.release}
        self.arrival = asyncio.Event()
        self.permission = asyncio.Event()

    async def handle(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        try:
            head = await reader.readuntil(b"\r\n\r\n")
            lines = head.decode("ascii").split("\r\n")
            method, target, _ = lines[0].split(" ", 2)
            headers = {name.strip().lower(): value.strip() for name, _, value in (line.partition(":") for line in lines[1:] if line)}
            length = int(headers["content-length"]) if "content-length" in headers else None
            body = await reader.readexactly(length) if length is not None else None
            route = self.routes.get(target)

            if route is None:
                await self.respond(writer, 404, [], b"no route")
                return

            await route(writer, method, body)
        except (asyncio.IncompleteReadError, ConnectionError):
            return
        finally:
            writer.close()

    async def respond(self, writer: asyncio.StreamWriter, status: int, headers: list[tuple[str, str]], body: bytes) -> None:
        lines = [f"HTTP/1.1 {status} Fixture", f"Content-Length: {len(body)}", "Connection: close", *(f"{name}: {value}" for name, value in headers)]
        writer.write(("\r\n".join(lines) + "\r\n\r\n").encode("ascii") + body)
        await writer.drain()

    async def hello(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        await self.respond(writer, 200, [("Content-Type", "text/plain")], b"hello")

    async def delay(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        await asyncio.sleep(0.3)
        await self.respond(writer, 200, [], b"late")

    # The chunked body arrives in pieces that split both chunk sizes and chunk data across separate writes.
    async def chunks(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        writer.write(b"HTTP/1.1 200 Fixture\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n")
        for piece in (b"5\r\nhel", b"lo\r\n", b"8\r\n, chunk", b"s\r\n0\r\n\r\n"):
            await writer.drain()
            await asyncio.sleep(0.02)
            writer.write(piece)
        await writer.drain()

    async def cookies(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        await self.respond(writer, 200, [("Set-Cookie", "a=1"), ("Set-Cookie", "b=2")], b"")

    async def empty(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        await self.respond(writer, 200, [], b"")

    # The echo reports whether the request had a body at all, so the client can prove an absent body differs from an empty one.
    async def echo(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        presence = "absent" if body is None else "present"
        await self.respond(writer, 200, [("X-Method", method), ("X-Body", presence)], body or b"")

    async def missing(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        await self.respond(writer, 404, [], b"missing")

    async def disconnect(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        writer.write(b"HTTP/1.1 200 Fixture\r\nContent-Length: 100\r\nConnection: close\r\n\r\npartial")
        await writer.drain()

    async def stall(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        await asyncio.sleep(60)

    # A held request replies only after another request releases it, so a check cancels it while it is certainly in flight.
    async def hold(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        permission = self.permission
        self.arrival.set()
        await permission.wait()
        await self.respond(writer, 200, [], b"held")

    # Replies once the held request reached the server.
    async def held(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        await self.arrival.wait()
        await self.respond(writer, 200, [], b"arrived")

    # Each release ends one round, so the next held request waits for a release of its own.
    async def release(self, writer: asyncio.StreamWriter, method: str, body: bytes | None) -> None:
        self.permission.set()
        self.arrival = asyncio.Event()
        self.permission = asyncio.Event()
        await self.respond(writer, 200, [], b"released")

    async def serve(self) -> None:
        server = await asyncio.start_server(self.handle, "127.0.0.1", 0)
        port = server.sockets[0].getsockname()[1]
        print(f"PORT {port}", flush=True)
        async with server:
            await server.serve_forever()


def main() -> None:
    try:
        asyncio.run(FixtureServer().serve())
    except KeyboardInterrupt:
        sys.exit(0)


if __name__ == "__main__":
    main()
