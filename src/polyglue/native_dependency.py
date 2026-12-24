from collections.abc import Iterable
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
    dependencies: "tuple[NativeDependency, ...]" = ()
    # The C++ umbrella header of the module, which only the C++ target writes.
    cpp_header: str = ""

    # The modules reached through the dependencies, each once.
    @staticmethod
    def reached(dependencies: "Iterable[NativeDependency]") -> "tuple[NativeDependency, ...]":
        found: dict[tuple[str, ...], NativeDependency] = {}

        for dependency in dependencies:
            for item in (dependency, *NativeDependency.reached(dependency.dependencies)):
                found.setdefault(item.plan.module, item)

        return tuple(found.values())
