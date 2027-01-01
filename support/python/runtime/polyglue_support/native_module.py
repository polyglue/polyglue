from collections.abc import Callable
from typing import Any

from polyglue_support.native_binary import NativeBinary


# The native functions of one generated module, which the first use of one loads from the app binary.
class NativeModule:
    def __init__(self, name: str, contract: str) -> None:
        self.name = name
        self.contract = contract
        self.loaded = False

    def __getattr__(self, function: str) -> Callable[..., Any]:
        self.load()

        if function not in self.__dict__:
            raise AttributeError(f"Module {self.name} has no native function {function}")

        implementation: Callable[..., Any] = self.__dict__[function]
        return implementation

    # Fails when the app binary was built from another version of the IDL.
    def load(self) -> None:
        if not self.loaded:
            self.__dict__.update(NativeBinary.functions(self.name, self.contract))
            self.loaded = True
