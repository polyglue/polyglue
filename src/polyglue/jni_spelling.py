from collections.abc import Mapping

from polyglue.cpp_spelling import CppSpelling
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType


# Writes the C++ types that the JNI support converts. Where two types of the JVM have one C++ type, it names the generated type that tells them apart: an array, a callback or an external type with an adapter.
class JniSpelling(CppSpelling):
    def __init__(self, plan: NativePlan, namespace: str, namespaces: Mapping[tuple[str, ...], str], language: str, adapted: frozenset[tuple[str, ...]]) -> None:
        super().__init__(plan, namespace, namespaces)
        self.plain = CppSpelling(plan, namespace, namespaces)
        self.language = language
        self.adapted = adapted

    def spell(self, native_type: NativeType, local: bool) -> str:
        if native_type.external in self.adapted:
            return self.marker(native_type.external[:-1], native_type.external[-1])

        # The class of an instance describes its fields, so the C++ template keeps its own arguments.
        if native_type.generic:
            return self.plain.spell(native_type, local)

        element = native_type.record_element or native_type.list_element or native_type.array_element

        if element is not None and native_type.identity[0] == "array":
            return f"polyglue::jni::Array<{self.spell(element, local)}>"

        # A list of these numbers is a vector of bytes in C++.
        if element is not None and element.identity == ("uint8",) and element.external not in self.plan.cpp_adapters:
            return "polyglue::jni::List<std::uint8_t>"

        if native_type.callback:
            return self.marker(native_type.identity[:-1], native_type.cpp_name)

        return super().spell(native_type, local)

    # The generated type of a declaration, in a namespace for the language inside the one of its module.
    def marker(self, module: tuple[str, ...], name: str) -> str:
        return f"{self.scope(self.namespaces[module])}{self.language}::{name}"
