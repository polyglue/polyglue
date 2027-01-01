from polyglue.annotation_rule import AnnotationRule

DECLARATIONS = frozenset({"record", "variant", "interface", "enum", "flags", "callback", "constant", "specialization"})
TYPES = frozenset({"record", "variant", "interface", "enum", "flags", "callback"})
MEMBERS = frozenset({"field", "method", "parameter", "enum_member", "variant_case"})
APPLE_PLATFORMS = frozenset({"ios", "macos", "tvos", "watchos", "visionos", "catalyst"})
NAME_TARGETS = {
    "c": frozenset(),
    "cpp": frozenset({"cpp"}),
    "java": frozenset({"java"}),
    "kotlin": frozenset({"kotlin"}),
    "objc": frozenset({"objc"}),
    "swift": frozenset({"swift"}),
    "python": frozenset({"python"}),
    "dart": frozenset({"dart"}),
    "csharp": frozenset({"csharp"}),
    "javascript": frozenset({"wasm"}),
    "typescript": frozenset({"wasm"}),
}

# The languages that create an implementation the IDL names, with the implementation marker each one answers to.
IMPLEMENTATION_NAMESPACES = {"kotlin": "kotlin", "java": "java", "swift": "swift", "objc": "objc", "dart": "dart", "javascript": "js", "python": "python", "csharp": "csharp"}

# The native functions behind other languages carry the C name, so a C name applies to every target. The other names apply only to their own target.
ANNOTATIONS: dict[tuple[str, ...], AnnotationRule] = (
    {
        ("deprecated",): AnnotationRule(DECLARATIONS - {"specialization"}, "string"),
        ("ownership",): AnnotationRule(frozenset({"parameter"}), "string", values=frozenset({"scoped", "retained"})),
        ("platform", "apple"): AnnotationRule(TYPES | {"method"}, "apple", frozenset({"swift", "objc"})),
        ("swift", "label"): AnnotationRule(frozenset({"parameter"}), "string", frozenset({"swift"})),
        ("swift", "main_actor"): AnnotationRule(frozenset({"interface", "method"}), "none", frozenset({"swift"})),
        ("swift", "nothrow"): AnnotationRule(frozenset({"interface", "method"}), "none", frozenset({"swift"})),
        ("objc", "selector"): AnnotationRule(frozenset({"method"}), "string", frozenset({"objc"})),
    }
    | {(namespace, "name"): AnnotationRule(DECLARATIONS | MEMBERS, "string", targets) for namespace, targets in NAME_TARGETS.items()}
    | {(namespace, "implementation"): AnnotationRule(frozenset({"interface"}), "string", NAME_TARGETS[namespace]) for namespace in IMPLEMENTATION_NAMESPACES}
)
