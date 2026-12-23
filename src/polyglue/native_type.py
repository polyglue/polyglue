import re
from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class NativeType:
    identity: tuple[str, ...]
    c_name: str
    cpp_name: str
    boolean: bool = False
    float_width: int = 0
    nominal: str = ""
    value_kind: str = ""
    owned_name: str = ""
    result_arguments: "tuple[NativeType, ...]" = ()
    optional_payload: "NativeType | None" = None
    array_element: "NativeType | None" = None
    list_element: "NativeType | None" = None
    captures_list: bool = False
    interface: str = ""
    captures_providers: bool = False
    callback: bool = False
    lifetime: str = ""
    stream: str = ""
    stream_element: "NativeType | None" = None
    buffer: str = ""
    captures_buffers: bool = False
    # A value that holds a weak reference at any depth. Word-based glue retains, transfers and releases its weak tickets like owners, and an async operation or stream does not take one yet because it would keep the weak ticket after the caller released it.
    captures_weak: bool = False
    # A record that holds an interface, callback, DataRef, weak reference, stream or token at any depth keeps capability identity, and a record that holds an external type an adapter converts keeps the host equality, so neither gets derived equality (sections 5.8 and 5.13).
    holds_capability: bool = False
    # A record that holds a callback at any depth, which a target without async callbacks cannot pass through an async operation.
    holds_callbacks: bool = False
    # The languages whose adapters convert an external type that a record holds at any depth, also inside the records of other modules, so converting the record on them can fail.
    adapted: frozenset[str] = frozenset()
    # A record that holds, at any depth, an external type whose C++ adapter makes a representation with storage of its own. The C value borrows that storage, so the conversion keeps the representation.
    keeps_representation: bool = False
    record_element: "NativeType | None" = None
    variant: bool = False
    temporal: str = ""
    uuid: bool = False
    generic: str = ""
    cancellation: bool = False
    # The interface a weak reference names. A weak reference never retains its provider.
    weak_target: "NativeType | None" = None
    set_key: "NativeType | None" = None
    map_value: "NativeType | None" = None
    instance: str = ""
    # The concrete arguments of a generic instance, so a target without C++ templates can name the instance from them.
    generic_arguments: "tuple[NativeType, ...]" = ()
    # The module that defines the generic record of an instance, whose C++ namespace holds the template the instance specializes.
    generic_module: tuple[str, ...] = ()
    # The external type the IDL names where this type is its canonical representation.
    external: tuple[str, ...] = ()

    # A stream codec is a private C++ type, named from the stream identity so that public stream types never show C names.
    @property
    def stream_codec(self) -> str:
        words = re.findall(r"[A-Za-z0-9]+", " ".join(self.identity))
        return "".join(word[:1].upper() + word[1:] for word in words) + "Codec"

    # The C name of an optional value, result, list, set, map or stream, which each module that writes one declares for itself. Any other type has none.
    @property
    def container_name(self) -> str:
        if self.stream:
            return self.stream

        return self.c_name if self.optional_payload or self.result_arguments or self.record_element or self.set_key else ""

    # A DataView or MutableDataView borrows memory only for the synchronous call that receives it (section 12.1).
    @property
    def scoped_view(self) -> bool:
        return self.buffer in {"view", "mutable"}

    @property
    def data_ref(self) -> bool:
        return self.buffer == "reference"

    # A value that is itself one owner token: an interface reference, a DataRef owner or a weak ticket.
    @property
    def owner_token(self) -> bool:
        return bool(self.interface) or self.data_ref or self.weak_target is not None

    # An async operation retains in place every interface reference, DataRef owner and weak ticket a value holds, so it keeps them alive past the call.
    @property
    def captures_tokens(self) -> bool:
        return self.captures_providers or self.captures_buffers or self.captures_weak

    # Word-based glue lends, retains, transfers and releases every interface reference, DataRef owner and weak ticket a value holds.
    @property
    def captures_owners(self) -> bool:
        return self.captures_providers or self.captures_buffers or self.captures_weak

    @property
    def record(self) -> bool:
        return len(self.identity) > 1 and not (self.nominal or self.interface or self.result_arguments or self.optional_payload or self.array_element or self.list_element or self.stream_element or self.record_element or self.set_key or self.weak_target)
