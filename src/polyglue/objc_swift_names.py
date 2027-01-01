from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class ObjcSwiftNames:
    enabled: bool = True
    remove_prefix: bool = True
    remove_suffix: bool = True
