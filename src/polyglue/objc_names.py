import re
from collections.abc import Iterable

from polyglue.native_plan import NativePlan
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

METHOD_FAMILY = re.compile(r"(alloc|copy|init|mutableCopy|new)(?:[A-Z]|$)")
OBJECT_PROPERTIES = frozenset({"autorelease", "class", "dealloc", "debugDescription", "description", "hash", "isProxy", "release", "retain", "retainCount", "self", "superclass"})
# The macros every Foundation header brings, which replace a member of the same name before the compiler sees it. The native contract already refuses the names that C and C++ reserve.
OBJC_MACROS = frozenset({"EOF", "FALSE", "INFINITY", "NAN", "NO", "NULL", "Nil", "TRUE", "YES", "nil"})
# The parameters a generated declaration adds after the IDL ones, and the words a parameter cannot take because Objective-C gives them meaning in a method or block.
OBJC_PARAMETERS = frozenset({"_cmd", "bycopy", "byref", "completion", "error", "id", "in", "inout", "instancetype", "nil", "oneway", "out", "result", "self", "super"})


# The parameters of a declaration under the names of the IDL. A name that Objective-C or the declaration already uses takes a Value suffix.
def objc_parameters(names: Iterable[str]) -> tuple[str, ...]:
    found: list[str] = []

    for name in names:
        while name in OBJC_PARAMETERS or name in OBJC_MACROS or name in found:
            name += "Value"

        found.append(name)

    return tuple(found)


# The Objective-C++ code of a module reads its C++ headers after Foundation, so a macro cannot be a name there either.
def check_cpp_macros(plan: NativePlan, span: SourceSpan) -> None:
    names = [*(item.type.cpp_name for item in (*plan.records, *plan.enums)), *(interface.cpp_name for interface in plan.interfaces), *(constant.cpp_name for constant in plan.constants)]
    names += [f"{record.type.cpp_name}.{field.cpp_name}" for record in plan.records for field in record.fields]
    names += [f"{definition.type.cpp_name}.{member.cpp_name}" for definition in plan.enums for member in definition.members]

    for interface in plan.interfaces:
        names += [f"{interface.cpp_name}.{constant.cpp_name}" for constant in interface.constants]

        for operation in (*interface.operations, *interface.statics):
            owner = f"{interface.cpp_name}.{operation.cpp_name}"
            names += [owner, *(f"{owner}.{argument.cpp_name}" for argument in operation.arguments)]

    for name in names:
        word = name.split(".")[-1]

        if word in OBJC_MACROS:
            raise SemanticError("OBJC_NAME_COLLISION", f"{word} is a macro in Objective-C, so it cannot name {name} in the C++ headers of the module. Rename it with @cpp.name", plan.place(name, span))


def check_macro(name: str, owner: str, span: SourceSpan) -> None:
    if name in OBJC_MACROS:
        raise SemanticError("OBJC_NAME_COLLISION", f"{name} is a macro in Objective-C, so it cannot name the {owner}. Rename it with @objc.name", span)
