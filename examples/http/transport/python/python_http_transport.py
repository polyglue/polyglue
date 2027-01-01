"""The Python HttpTransport over asyncio streams. Every request runs on the event loop that set the service, so a fetch suspends without holding a thread."""

import asyncio
import urllib.parse

from transport.http_header import HttpHeader
from transport.http_reply import HttpReply
from transport.http_request import HttpRequest
from transport.http_transport import HttpTransport


class PythonHttpTransport(HttpTransport):
    async def fetch(self, input: HttpRequest, body: bytes | None) -> HttpReply:
        url = urllib.parse.urlsplit(input.url)

        if url.scheme != "http" or url.hostname is None:
            raise ValueError(f"The Python transport sends plain HTTP only: {input.url}")

        reader, writer = await asyncio.open_connection(url.hostname, url.port or 80)

        try:
            target = (url.path or "/") + (f"?{url.query}" if url.query else "")
            lines = [f"{input.method} {target} HTTP/1.1", f"Host: {url.netloc}", "Connection: close", *(f"{field.name}: {field.value}" for field in input.headers)]

            # An absent body sends no Content-Length at all, so the server can tell it from an empty one.
            if body is not None:
                lines.append(f"Content-Length: {len(body)}")

            writer.write(("\r\n".join(lines) + "\r\n\r\n").encode("latin-1") + (body or b""))
            await writer.drain()
            return await PythonHttpTransport.reply(reader)
        finally:
            writer.close()
            await writer.wait_closed()

    # A body cut short by a disconnect raises IncompleteReadError, so the fetch fails instead of returning part of the body.
    @staticmethod
    async def reply(reader: asyncio.StreamReader) -> HttpReply:
        head = await reader.readuntil(b"\r\n\r\n")
        status_line, *fields = head.decode("latin-1").split("\r\n")
        status = int(status_line.split(" ", 2)[1])
        headers = [HttpHeader(name=name.strip(), value=value.strip()) for name, _, value in (field.partition(":") for field in fields if field)]
        names = {field.name.lower(): field.value for field in headers}

        if names.get("transfer-encoding", "").lower() == "chunked":
            return HttpReply(status=status, headers=headers, body=await PythonHttpTransport.chunks(reader))

        if "content-length" in names:
            return HttpReply(status=status, headers=headers, body=await reader.readexactly(int(names["content-length"])))

        return HttpReply(status=status, headers=headers, body=await reader.read())

    @staticmethod
    async def chunks(reader: asyncio.StreamReader) -> bytes:
        body = bytearray()

        while True:
            size = int((await reader.readuntil(b"\r\n")).split(b";", 1)[0].strip(), 16)

            if size == 0:
                break

            body += await reader.readexactly(size)
            await reader.readexactly(2)

        # Trailer fields end with an empty line, like the head.
        while await reader.readuntil(b"\r\n") != b"\r\n":
            pass

        return bytes(body)
