from polyglue.csharp_names import CsharpNames

SUPPORT = "PolyGlue"
SUPPORT_INTERNAL = "PolyGlue.Internal"


# The names one generated C# file uses without their namespace. The file imports what it names, and a name that something nearer hides is written in full.
class CsharpFile:
    # The declared names are the types of the module and of the modules it imports. The nearer names are the types that hide them, such as the cases of a variant, and the members are what an expression finds first.
    def __init__(self, namespace: str, own: frozenset[str], imported: frozenset[str], nearer: frozenset[str], members: frozenset[str], outdated: frozenset[str]) -> None:
        self.own = own
        self.namespace = namespace
        self.nearer = nearer
        self.hidden = own | nearer
        self.imported = imported
        self.members = members
        self.outdated = outdated
        # The deprecated types the file names, which the compiler would report in generated code.
        self.named_outdated: set[str] = set()
        self.namespaces: set[str] = set()
        self.aliases: dict[str, str] = {}

    # Another namespace of the same file, which shares its imports.
    def section(self, namespace: str, nearer: frozenset[str], members: frozenset[str]) -> "CsharpFile":
        section = CsharpFile(namespace, self.own, self.imported, nearer, members, self.outdated)
        section.named_outdated = self.named_outdated
        section.namespaces = self.namespaces
        section.aliases = self.aliases
        return section

    # A type of .NET, of the support or of the internal code of the module.
    def known(self, namespace: str, name: str, *, expression: bool = False) -> str:
        if name in self.hidden or name in self.imported or (expression and name in self.members):
            return f"global::{namespace}.{name}"

        self.namespaces.add(namespace)
        return name

    # A type that the module declares, or one that another module declares. A type of another module gets an import of its own, because its namespace can also hold a name that .NET uses.
    def declared(self, namespace: str, name: str, *, expression: bool = False) -> str:
        written = CsharpNames.type_name(name)
        full = f"{namespace}.{written}"
        own = self.namespace == namespace or self.namespace == f"{namespace}.Internal"
        hidden = self.nearer if own else self.hidden
        self.named_outdated |= self.outdated & {name}

        if name in hidden or (expression and name in self.members) or (not own and self.aliases.setdefault(name, full) != full):
            return f"global::{full}"

        return written

    # The attribute of a deprecated declaration, whose class has the import of any other name.
    def obsolete(self, attribute: str) -> str:
        return attribute.replace("Obsolete", self.known("System", "Obsolete"), 1) if attribute else ""

    # Finds the functions that read and write the types of a module.
    def extends(self, namespace: str) -> None:
        if namespace != self.namespace:
            self.namespaces.add(namespace)

    @property
    def usings(self) -> list[str]:
        ordered = sorted(self.namespaces, key=lambda name: (name.split(".")[0] != "System", name))
        return [*ordered, *(f"{CsharpNames.type_name(name)} = {full}" for name, full in sorted(self.aliases.items()))]
