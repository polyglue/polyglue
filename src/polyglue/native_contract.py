import json
from hashlib import sha256

from polyglue.native_plan import NativePlan


def contract_words(plan: NativePlan) -> tuple[int, ...]:
    records = [(record.type.identity, [(field.logical_name, field.type.identity) for field in record.fields]) for record in plan.records]
    interfaces = [interface.contract.hex() for interface in plan.interfaces]
    descriptor = json.dumps((plan.module, records, interfaces), separators=(",", ":")).encode("ascii")
    digest = sha256(descriptor).digest()
    return tuple(int.from_bytes(digest[index : index + 8], "little") for index in range(0, len(digest), 8))
