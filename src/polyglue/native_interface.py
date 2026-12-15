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
    ancestors: "tuple[NativeInterface, ...]" = ()
    identity: str = ""
    statics: tuple[NativeOperation, ...] = ()
    implementations: tuple[str, ...] = ()
    statics_of: str = ""
    # The class the target's generated code creates the first time a call reaches the empty service slot, named in the IDL.
    implementation: str = ""
    # The Dart class the web glue declares, because Dart Web runs on the WebAssembly instance the web glue serves.
    web_implementation: str = ""
    # Dart Web implements the interface through the generated JavaScript bundle.
    web_host: bool = False

    # A pure static interface only hosts static operations, so it has no instances, provider, proxy or service slot.
    @property
    def pure_static(self) -> bool:
        return bool(self.statics) and not self.operations and not self.ancestors

    # Djinni splits the roles: a language that a marker names can implement the interface, and every other language only calls it.
    def implementable_in(self, language: str) -> bool:
        return not self.pure_static and (not self.implementations or language in self.implementations)

    # The generated JavaScript bundle takes an object for an interface JavaScript implements, and for one Dart Web implements through it. Its TypeScript types still follow the markers.
    def hosted_in_js(self) -> bool:
        return self.implementable_in("js") or (self.web_host and self.implementable_in("dart"))
