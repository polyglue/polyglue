from polyglue.name_words import NAME_WORDS, NameWords
from polyglue.native_field import NativeField
from polyglue.swift_profile import swift_identifier, swift_label


# A method names each parameter after its label, or after the IDL name when the label is omitted, and copies it to a private name before the body declares any local.
def swift_parameters(arguments: tuple[NativeField, ...], reserved: tuple[str, ...] = (), words: NameWords = NAME_WORDS) -> tuple[str, ...]:
    names: list[str] = []

    for argument in arguments:
        name = argument.cpp_name if argument.cpp_name != "_" else words.resolve(argument.logical_name, "camelCase")

        while name in reserved or name in names:
            name += "Value"

        names.append(name)

    return tuple(names)


def swift_parameter(label: str, name: str) -> str:
    local = swift_identifier(name)
    shown = swift_label(label)
    return local if shown == local else f"{shown} {local}"
