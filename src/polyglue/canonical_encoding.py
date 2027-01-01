from hashlib import sha256

type CanonicalValue = None | bool | int | str | bytes | tuple[CanonicalValue, ...]

FORMAT = "polyglue.canonical.1"


def canonical_digest(domain: str, value: CanonicalValue) -> bytes:
    encoded = bytearray()
    encode_value((FORMAT, domain, value), encoded)
    return sha256(encoded).digest()


def canonical_bytes(value: CanonicalValue) -> bytes:
    encoded = bytearray()
    encode_value(value, encoded)
    return bytes(encoded)


def encode_value(value: CanonicalValue, encoded: bytearray) -> None:
    if value is None:
        encoded += b"N"
        return

    if isinstance(value, bool):
        encoded += b"T" if value else b"F"
        return

    if isinstance(value, int):
        width = (value.bit_length() + 8) // 8
        append_payload(b"I", value.to_bytes(width, "big", signed=True), encoded)
        return

    if isinstance(value, str):
        append_payload(b"S", value.encode("utf-8"), encoded)
        return

    if isinstance(value, bytes):
        append_payload(b"B", value, encoded)
        return

    encoded += b"L" + len(value).to_bytes(4, "big")

    for item in value:
        encode_value(item, encoded)


def append_payload(tag: bytes, payload: bytes, encoded: bytearray) -> None:
    encoded += tag + len(payload).to_bytes(4, "big") + payload
