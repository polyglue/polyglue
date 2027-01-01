from dataclasses import dataclass

from polyglue.variant_case import VariantCase


@dataclass(frozen=True, slots=True)
class VariantBody:
    cases: tuple[VariantCase, ...]
