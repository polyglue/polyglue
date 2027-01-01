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
    result_arguments: "tuple[NativeType, ...]" = ()
    optional_payload: "NativeType | None" = None
    array_element: "NativeType | None" = None
    list_element: "NativeType | None" = None
    interface: str = ""
    callback: bool = False
    # A callback whose caller awaits its answer, so its closure outlives the call that receives it.
    async_callback: bool = False
    lifetime: str = ""
    stream: str = ""
    stream_element: "NativeType | None" = None
    buffer: str = ""
    # A value that holds a live object at any depth: an interface, a callback, a DataRef or a weak reference.
    captures_tokens: bool = False
    # A record that holds an interface, callback, DataRef, weak reference or stream at any depth keeps capability identity, and a record that holds an external type an adapter converts keeps the host equality, so neither gets derived equality.
    holds_capability: bool = False
    # The languages whose adapters convert an external type that a record holds at any depth, also inside the records of other modules, so converting the record on them can fail.
    adapted: frozenset[str] = frozenset()
    record_element: "NativeType | None" = None
    variant: bool = False
    temporal: str = ""
    uuid: bool = False
    generic: str = ""
    # The interface a weak reference names. A weak reference never retains its provider.
    weak_target: "NativeType | None" = None
    set_key: "NativeType | None" = None
    map_value: "NativeType | None" = None
    instance: str = ""
    # The concrete arguments of a generic instance, so a target without C++ templates can name the instance from them.
    generic_arguments: "tuple[NativeType, ...]" = ()
    # The module that defines the generic record of an instance, whose C++ namespace holds the template the instance specializes.
    generic_module: tuple[str, ...] = ()
    # The type a generic record names as its parameter, which exists only in the fields of the record itself.
    parameter: bool = False
    # The external type the IDL names where this type is its canonical representation.
    external: tuple[str, ...] = ()

    # A DataView or MutableDataView borrows memory only for the synchronous call that receives it.
    @property
    def scoped_view(self) -> bool:
        return self.buffer in {"view", "mutable"}

    @property
    def data_ref(self) -> bool:
        return self.buffer == "reference"

    @property
    def record(self) -> bool:
        return len(self.identity) > 1 and not (self.stream or self.nominal or self.interface or self.result_arguments or self.optional_payload or self.array_element or self.list_element or self.stream_element or self.record_element or self.set_key or self.weak_target)
