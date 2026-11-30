from dataclasses import dataclass

from polyglue.abi_inventory import AbiInventory
from polyglue.native_plan import NativePlan


@dataclass(frozen=True, slots=True)
class NativeDependency:
    plan: NativePlan
    header: str
    namespace: str
    inventory: AbiInventory
    checked_types: frozenset[str]
