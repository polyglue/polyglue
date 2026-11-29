from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class NativeType:
    identity: tuple[str, ...]
    c_name: str
    cpp_name: str
    boolean: bool = False
    float_width: int = 0

    @property
    def record(self) -> bool:
        return len(self.identity) > 1
