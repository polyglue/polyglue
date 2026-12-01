import json
from hashlib import sha256

from polyglue.native_plan import NativePlan


class PublicApi:
    # The digest covers the names a target generates for its public declarations, so a rename changes it even when the ABI stays the same.
    @staticmethod
    def digest(plan: NativePlan) -> str:
        entries = [["namespace", plan.namespace]]
        entries.extend(["record", record.type.cpp_name, [field.cpp_name for field in record.fields]] for record in plan.records)
        entries.extend(["flags" if definition.flags else "enum", definition.type.cpp_name, [member.cpp_name for member in definition.members]] for definition in plan.enums)
        entries.extend(["interface", interface.cpp_name, [operation.cpp_name for operation in interface.operations], [operation.cpp_name for operation in interface.statics]] for interface in plan.interfaces)
        entries.extend(["constant", constant.cpp_name] for constant in plan.constants)
        entries.extend(["alias", alias.cpp_name] for alias in plan.aliases)
        return sha256(json.dumps(entries, sort_keys=True).encode("utf-8")).hexdigest()

    # Capabilities describe what the generated code contains. Verified cases come only from test evidence, never from the generator.
    @staticmethod
    def capabilities(plan: NativePlan) -> dict[str, list[str]]:
        kinds = {
            "records": plan.records,
            "enums": tuple(item for item in plan.enums if not item.flags),
            "flags": tuple(item for item in plan.enums if item.flags),
            "optionals": plan.optionals,
            "results": plan.results,
            "arrays": plan.arrays,
            "lists": plan.lists,
            "streams": plan.streams,
            "interfaces": tuple(item for item in plan.interfaces if not item.callback),
            "callbacks": tuple(item for item in plan.interfaces if item.callback),
            "constants": plan.constants,
            "generics": plan.templates,
        }
        operations = [operation for interface in plan.interfaces for operation in (*interface.operations, *interface.statics)]
        directions = {"async" if operation.async_contract is not None else "sync" for operation in operations}
        return {"types": sorted(name for name, items in kinds.items() if items), "calls": sorted(directions)}
