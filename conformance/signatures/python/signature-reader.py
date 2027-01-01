"""Print the public API of one generated package from its imported objects. A name the package exports starts at the margin and its members are indented."""

import dataclasses
import enum
import importlib
import inspect
import pkgutil
import re
import sys
import types
import typing


class SignatureReader:
    def __init__(self, package: str) -> None:
        self.package = package
        folder = importlib.import_module(package)
        # Each type has a module of its own, and the internal package is no public API.
        self.modules = [importlib.import_module(f"{package}.{found.name}") for found in pkgutil.iter_modules(folder.__path__) if not found.ispkg]

    # Python resolves every annotation of the signature, so a name that does not exist fails here.
    def signature(self, member: object) -> str:
        return self.unqualified(str(inspect.signature(member, eval_str=True)))

    def unqualified(self, text: str) -> str:
        return re.sub(rf"\b(?:{self.package}|polyglue_support)\.\w+\.", "", text)

    def members(self, exported: object) -> list[str]:
        if isinstance(exported, typing.TypeAliasType):
            return [f"type {exported.__name__} = {self.unqualified(repr(exported.__value__))}"]

        if isinstance(exported, types.GenericAlias):
            return [f"alias {self.unqualified(repr(exported))}"]

        if issubclass(exported, enum.Enum):
            return [f"enum {exported.__name__}", *(f"{member.name} = {member.value}" for member in exported)]

        if dataclasses.is_dataclass(exported):
            frozen = "frozen " if exported.__dataclass_params__.frozen else ""
            return [f"{frozen}dataclass {exported.__name__}{self.signature(exported).removesuffix(' -> None')}"]

        return [f"class {exported.__name__}", *self.functions(exported)]

    # Names that start with polyglue belong to the generated code, so they are no public API.
    def functions(self, owner: type) -> list[str]:
        members = [(name, inspect.getattr_static(owner, name)) for name in dir(owner) if not name.startswith(("_", "polyglue"))]
        return [self.function(name, member) for name, member in members]

    def function(self, name: str, member: object) -> str:
        if not isinstance(member, (staticmethod, classmethod)) and not inspect.isfunction(member):
            return f"{type(member).__name__} {name}"

        function = member if inspect.isfunction(member) else member.__func__
        kind = "" if inspect.isfunction(member) else f"{type(member).__name__} "
        return f"{kind}{'async ' if inspect.iscoroutinefunction(function) else ''}def {name}{self.signature(function)}"

    # What each module declares itself, without the names it imports.
    def exports(self) -> dict[str, object]:
        found = {name: value for module in self.modules for name, value in vars(module).items() if isinstance(value, types.GenericAlias) or getattr(value, "__module__", "") == module.__name__}
        return {name: found[name] for name in sorted(found, key=str.lower) if not name.startswith("_")}

    def listing(self) -> list[str]:
        lines = []

        for name, exported in self.exports().items():
            lines.append(name)
            lines.extend(f"    {member}" for member in self.members(exported))

        return lines


if __name__ == "__main__":
    sys.path.insert(0, sys.argv[1])
    print("\n".join(SignatureReader(sys.argv[2]).listing()))
