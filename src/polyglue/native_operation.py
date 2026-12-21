from dataclasses import dataclass

from polyglue.native_field import NativeField
from polyglue.native_type import NativeType

# The names that the public C functions and provider table members give their own parameters and locals, and the allocation functions their bodies call.
C_WRAPPER_NAMES = frozenset({"calloc", "cancellation", "completion", "context", "cookie", "details", "execution", "free", "operation", "owner", "result", "resultCookie", "started", "state", "status", "submit", "user", "watch"})


@dataclass(frozen=True, slots=True)
class NativeOperation:
    logical_name: str
    c_name: str
    cpp_name: str
    function: str
    arguments: tuple[NativeField, ...]
    result: NativeType
    async_prefix: str
    async_contract: bytes | None
    selector: str = ""
    # The public C function of a static operation, which an operation of the hidden statics interface backs.
    entry: str = ""

    # The public C declarations name each parameter after the IDL. A name the declaration already uses takes a Value suffix until it is unique.
    @property
    def c_parameters(self) -> tuple[str, ...]:
        names: list[str] = []

        for argument in self.arguments:
            name = argument.c_name

            while name in C_WRAPPER_NAMES or name in names:
                name += "Value"

            names.append(name)

        return tuple(names)
