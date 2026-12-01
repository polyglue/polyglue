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
    result_arguments: tuple[NativeType, ...] = ()
    optional_payload: NativeType | None = None
    array_element: NativeType | None = None
    list_element: NativeType | None = None
    captures_list: bool = False
    interface: str = ""
    captures_providers: bool = False
    callback: bool = False
    lifetime: str = ""
    stream: str = ""
    stream_element: NativeType | None = None
    buffer: str = ""
    captures_buffers: bool = False
    record_element: NativeType | None = None
    variant: bool = False
    temporal: str = ""
    uuid: bool = False
    generic: str = ""
    cancellation: bool = False
    set_key: NativeType | None = None
    map_value: NativeType | None = None
    instance: str = ""

    # A stream codec is a private C++ type, named from the stream identity so that public stream types never show C names.
    @property
    def stream_codec(self) -> str:
        words = re.findall(r"[A-Za-z0-9]+", " ".join(self.identity))
        return "".join(word[:1].upper() + word[1:] for word in words) + "Codec"

    @property
    def record(self) -> bool:
        return len(self.identity) > 1 and not (self.nominal or self.interface or self.result_arguments or self.optional_payload or self.array_element or self.list_element or self.stream_element or self.record_element or self.set_key)
