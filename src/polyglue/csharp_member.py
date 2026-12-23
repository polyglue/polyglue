from dataclasses import dataclass


# One member a generated Equals and GetHashCode compare: its property, and the expression that compares it, with the static field that keeps a structural comparer when the default one of its type does not follow the PolyGlue rule.
@dataclass(frozen=True, slots=True)
class CsharpMember:
    name: str
    type: str
    comparer: str
    field: str = ""
