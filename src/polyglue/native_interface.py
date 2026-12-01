from dataclasses import dataclass

from polyglue.native_operation import NativeOperation


@dataclass(frozen=True, slots=True)
class NativeInterface:
    c_name: str
    cpp_name: str
    operations: tuple[NativeOperation, ...]
    contract: bytes
    has_async: bool
    callback: bool = False
    base: tuple[str, ...] | None = None
    ancestors: tuple[NativeInterface, ...] = ()
    identity: str = ""
    statics: tuple[NativeOperation, ...] = ()
    implementations: tuple[str, ...] = ()
    statics_of: str = ""

    # Djinni splits the roles: a language that a marker names can implement the interface, and every other language only calls it.
    def implementable_in(self, language: str) -> bool:
        return not self.implementations or language in self.implementations
