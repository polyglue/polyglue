from polyglue.canonical_encoding import CanonicalValue, canonical_digest
from polyglue.native_plan import NativePlan

# The languages whose calls write the parameter names, so a renamed parameter breaks the caller. The others pass arguments by position.
NAMED_ARGUMENTS = frozenset({"swift", "objc", "kotlin", "python", "csharp"})


class PublicApi:
    # The digest covers what the code of one target calls: its package, the generated names and types of its public declarations with everything they reach, and the parameter names and labels a call writes. A rename changes it even when the ABI stays the same.
    @staticmethod
    def digest(plan: NativePlan, target: str, package: tuple[str, ...], labels: str) -> str:
        declarations = tuple((fingerprint.identity, fingerprint.public) for fingerprint in plan.fingerprints)
        aliases = tuple(sorted((alias.c_name, alias.cpp_name) for alias in plan.aliases))
        value = (target, package, declarations, aliases, PublicApi.parameters(plan, labels) if target in NAMED_ARGUMENTS else ())
        return canonical_digest("public.module", value).hex()

    @staticmethod
    def parameters(plan: NativePlan, labels: str) -> CanonicalValue:
        operations = [(interface.identity, operation) for interface in plan.interfaces for operation in (*interface.operations, *interface.statics)]
        named = tuple((identity, operation.cpp_name, operation.selector, tuple(argument.cpp_name for argument in operation.arguments)) for identity, operation in operations)
        return (labels, named)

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
            "constants": (*plan.constants, *plan.interface_constants),
            "generics": plan.templates,
        }
        operations = [operation for interface in plan.interfaces for operation in (*interface.operations, *interface.statics)]
        directions = {"async" if operation.asynchronous else "sync" for operation in operations}
        return {"types": sorted(name for name, items in kinds.items() if items), "calls": sorted(directions)}
