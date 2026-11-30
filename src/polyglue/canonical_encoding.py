from hashlib import sha256

type CanonicalValue = None | bool | int | str | bytes | tuple[CanonicalValue, ...]

_FORMAT = "polyglue.canonical.1"


def canonical_digest(domain: str, value: CanonicalValue) -> bytes:
    encoded = bytearray()
    _encode((_FORMAT, domain, value), encoded)
    return sha256(encoded).digest()


def canonical_bytes(value: CanonicalValue) -> bytes:
    encoded = bytearray()
    _encode(value, encoded)
    return bytes(encoded)


def _encode(value: CanonicalValue, encoded: bytearray) -> None:
    if value is None:
        encoded += b"N"
        return

    if isinstance(value, bool):
        encoded += b"T" if value else b"F"
        return

    if isinstance(value, int):
        width = (value.bit_length() + 8) // 8
        _payload(b"I", value.to_bytes(width, "big", signed=True), encoded)
        return

    if isinstance(value, str):
        _payload(b"S", value.encode("utf-8"), encoded)
        return

    if isinstance(value, bytes):
        _payload(b"B", value, encoded)
        return

    encoded += b"L" + len(value).to_bytes(4, "big")

    for item in value:
        _encode(item, encoded)


def _payload(tag: bytes, payload: bytes, encoded: bytearray) -> None:
    encoded += tag + len(payload).to_bytes(4, "big") + payload
