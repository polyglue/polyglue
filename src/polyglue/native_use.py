from collections.abc import Iterator
from dataclasses import dataclass

from polyglue.native_type import NativeType


# One declaration a type names. A type that is held only through a list, a pointer or a function signature works before the declaration is complete.
@dataclass(frozen=True, slots=True)
class NativeUse:
    type: NativeType
    complete: bool
    # The use names the generic record itself, and its arguments are uses of their own.
    template: bool = False

    # The declarations a type names, without the ones inside an external type that the app converts.
    @staticmethod
    def of(native_type: NativeType, converted: frozenset[tuple[str, ...]] = frozenset(), complete: bool = True) -> "Iterator[NativeUse]":
        if native_type.external in converted or native_type.parameter:
            return

        element = native_type.record_element or native_type.list_element or native_type.array_element

        if element is not None:
            yield from NativeUse.of(element, converted, False)
            return

        inner = (native_type.optional_payload, native_type.set_key, native_type.map_value, native_type.stream_element, *native_type.result_arguments)

        if any(inner):
            for item in inner:
                if item is not None:
                    yield from NativeUse.of(item, converted, complete)

            return

        if native_type.weak_target is not None:
            yield NativeUse(native_type.weak_target, False)
            return

        if native_type.generic:
            yield NativeUse(native_type, complete, True)

            for argument in native_type.generic_arguments:
                yield from NativeUse.of(argument, converted, complete)

            return

        if len(native_type.identity) > 1:
            yield NativeUse(native_type, complete)
