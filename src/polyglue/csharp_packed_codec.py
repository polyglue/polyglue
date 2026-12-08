from dataclasses import dataclass


# The writer and reader of one packed C# list, set or map: the element type, the runtime reader, the element statements and the packed layout of each element.
@dataclass(frozen=True, slots=True)
class CsharpPackedCodec:
    name: str
    type: str
    element: str
    reader: str
    arguments: str
    write: str
    read: str
    width: int
    slots: tuple[int, ...]
