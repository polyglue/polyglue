from dataclasses import dataclass

from polyglue.native_field import NativeField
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
    ancestors: "tuple[NativeInterface, ...]" = ()
    identity: str = ""
    statics: tuple[NativeOperation, ...] = ()
    implementations: tuple[str, ...] = ()
    # The class the target's generated code creates the first time a call reaches the empty service slot, named in the IDL.
    implementation: str = ""
    # The classes of the languages that share the wire bridge, by language. Every binary knows all of them, and the runtime creates the one of the language that runs.
    wire_implementations: tuple[tuple[str, str], ...] = ()
    # The named Swift implementation is created on the main actor.
    main_actor: bool = False
    # The numbers, flags and text the interface groups under its name, such as Theme.DARK.
    constants: tuple[NativeField, ...] = ()

    # A pure static interface only hosts static operations and constants, so it has no instances, provider, proxy or service slot.
    @property
    def pure_static(self) -> bool:
        return bool(self.statics or self.constants) and not self.operations and not self.ancestors

    # A group of constants calls nothing, so a target declares it and writes no binding for it.
    @property
    def constant_group(self) -> bool:
        return self.pure_static and not self.statics

    # The names of the interface's own operations that overload inherited ones. A target whose overloads hide the base ones brings those back into scope.
    @property
    def inherited_overloads(self) -> tuple[str, ...]:
        inherited = {operation.cpp_name for ancestor in self.ancestors for operation in ancestor.operations}
        return tuple(sorted({operation.cpp_name for operation in self.operations} & inherited))

    # Djinni splits the roles: a language that a marker names can implement the interface, and every other language only calls it.
    def implementable_in(self, language: str) -> bool:
        return not self.pure_static and (not self.implementations or language in self.implementations)
