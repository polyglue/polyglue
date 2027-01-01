from enum import StrEnum


class DeclarationKind(StrEnum):
    RECORD = "record_decl"
    ENUM = "enum_decl"
    FLAGS = "flags_decl"
    VARIANT = "variant_decl"
    INTERFACE = "interface_decl"
    CALLBACK = "callback_decl"
    CONSTANT = "const_decl"
    SPECIALIZATION = "specialization"
    EXTERNAL = "external"
