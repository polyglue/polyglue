import builtins
import json
import keyword
from collections.abc import Mapping
from collections.abc import Set as AbstractSet
from dataclasses import dataclass, replace
from datetime import date, datetime, timedelta

from polyglue.collection_value import CollectionValue
from polyglue.native_defaults import float_from_bits
from polyglue.native_field import NativeField
from polyglue.native_operation import NativeOperation
from polyglue.native_type import NativeType
from polyglue.temporal_literal import EPOCH

BUILTINS = frozenset(dir(builtins))
TEMPORAL_TYPES = {"date": "date", "time": "time", "timestamp": "datetime", "duration": "timedelta"}


# Where Python code finds the declarations a file can name: the module of each one, the ones the file must import late, the host types of adapted external types and the names of the members of each enum.
@dataclass(frozen=True, slots=True)
class PythonScope:
    modules: Mapping[str, str]
    cyclic: AbstractSet[str]
    hosts: Mapping[tuple[str, ...], tuple[str, str]]
    members: Mapping[tuple[str, int], str]
    # The import package of the module.
    package: str


# The names of one generated Python file. It writes each name as short as it can and collects the imports that name needs.
class PythonNames:
    # A member of a class hides the name it takes from the rest of the class, so the file writes that name with its module.
    def __init__(self, scope: PythonScope, own: str, declared: AbstractSet[str], hidden: AbstractSet[str]) -> None:
        self.scope = scope
        self.own = own
        self.hidden = hidden
        # The module of each short name, which is empty for the names the file declares itself.
        self.taken = dict.fromkeys(declared, "")
        self.modules: set[str] = set()
        self.late: set[str] = set()
        self.quoted = False

    def member(self, module: str, name: str) -> str:
        # A declaration with the name of a built-in would replace it for the whole file.
        if name in self.hidden or (name in BUILTINS and module != "builtins") or self.taken.setdefault(name, module) != module:
            self.modules.add(module)
            return f"{module}.{name}"

        return name

    def builtin(self, name: str) -> str:
        return self.member("builtins", name) if name in self.hidden or name in self.taken else name

    def support(self, module: str, name: str) -> str:
        return self.member(f"polyglue_support.{module}", name)

    # A name of the internal file of the module.
    def internal(self, name: str) -> str:
        return self.member(f"{self.scope.package}.internal.native", name)

    # A declaration of the IDL by its C name. The file itself and a file that needs this one back are not complete yet, so their names are quoted.
    def declared(self, c_name: str, name: str) -> str:
        if c_name == self.own:
            self.quoted = True
            return name

        module = self.scope.modules[c_name]

        if c_name in self.scope.cyclic:
            self.quoted = True
            self.late.add(module)
            return f"{module}.{name}"

        return self.member(module, name)

    def hint(self, native_type: NativeType) -> str:
        self.quoted = False
        text = self.bare(native_type)
        return f'"{text}"' if self.quoted else text

    # The hint without quotes, for a type alias, which Python reads only when something asks for it.
    def bare(self, native_type: NativeType) -> str:
        if native_type.external in self.scope.hosts:
            return self.member(*self.scope.hosts[native_type.external])

        if native_type.parameter:
            return native_type.cpp_name

        if native_type.optional_payload is not None:
            return f"{self.bare(native_type.optional_payload)} | None"

        if native_type.stream_element is not None:
            return f"{self.member('collections.abc', 'AsyncIterator')}[{self.bare(native_type.stream_element)}]"

        if native_type.result_arguments:
            success, failure = (self.bare(argument) for argument in native_type.result_arguments)
            return f"{self.support('success', 'Success')}[{success}] | {self.support('failure', 'Failure')}[{failure}]"

        element = native_type.record_element or native_type.array_element or native_type.list_element

        if element is not None:
            return self.builtin("bytes") if element.identity == ("uint8",) else f"{self.member('collections.abc', 'Sequence')}[{self.bare(element)}]"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"{self.member('collections.abc', 'Mapping')}[{self.bare(native_type.set_key)}, {self.bare(native_type.map_value)}]"

        if native_type.set_key is not None:
            return f"{self.member('collections.abc', 'Set')}[{self.bare(native_type.set_key)}]"

        if native_type.weak_target is not None:
            return f"{self.support('weak_ref', 'PolyGlueWeakRef')}[{self.bare(native_type.weak_target)}]"

        if native_type.generic:
            name = self.declared(".".join((*native_type.generic_module, native_type.generic)), native_type.generic)
            return f"{name}[{', '.join(self.bare(argument) for argument in native_type.generic_arguments)}]"

        return self.simple(native_type)

    def simple(self, native_type: NativeType) -> str:
        if native_type.interface or native_type.record or native_type.nominal:
            return self.declared(native_type.interface or native_type.c_name, native_type.cpp_name)

        if native_type.buffer:
            return self.support("data", "PolyGlueData")

        if native_type.temporal:
            return self.member("datetime", TEMPORAL_TYPES[native_type.temporal])

        if native_type.uuid:
            return self.member("uuid", "UUID")

        if native_type.c_name == "void":
            return "None"

        if native_type.value_kind:
            return self.builtin("str" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "bytes")

        return self.builtin("bool" if native_type.boolean else "float" if native_type.float_width else "int")

    def signature(self, operation: NativeOperation, receiver: bool) -> str:
        parameters = [*(("self",) if receiver else ()), *(f"{argument.cpp_name}: {self.hint(argument.type)}" for argument in operation.arguments)]
        return f"{'async ' if operation.async_prefix else ''}def {operation.cpp_name}({', '.join(parameters)}) -> {self.hint(operation.result)}"

    def callable(self, operation: NativeOperation) -> str:
        result = self.bare(operation.result)
        answer = f"{self.member('collections.abc', 'Awaitable')}[{result}]" if operation.async_prefix else result
        return f"{self.member('collections.abc', 'Callable')}[[{', '.join(self.bare(argument.type) for argument in operation.arguments)}], {answer}]"

    # The Python literal of a declared default or constant.
    def default(self, field: NativeField) -> str:
        assert field.default is not None
        payload = field.default.payload
        native_type = field.type.optional_payload or field.type

        if payload is None:
            return "None"

        # A list or array is a tuple, so a constant or a shared default cannot change.
        if isinstance(field.default, CollectionValue):
            element = native_type.array_element or native_type.list_element
            assert element is not None

            if element.identity == ("uint8",):
                return 'b"' + "".join(f"\\x{value.payload:02x}" for value in payload) + '"'

            items = [self.default(replace(field, type=element, default=value)) for value in payload]
            return f"({items[0]},)" if len(items) == 1 else f"({', '.join(items)})"

        if native_type.temporal:
            assert isinstance(payload, int)
            return self.temporal(native_type.temporal, payload)

        # Generated Python writes double-quoted literals. Every byte is escaped, and JSON escapes are valid Python string escapes.
        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            assert isinstance(payload, bytes)
            return 'b"' + "".join(f"\\x{byte:02x}" for byte in payload) + '"'

        if isinstance(payload, bytes):
            return json.dumps(payload.decode("utf-8"), ensure_ascii=False)

        # The IDL accepts only finite float literals, and repr gives the shortest literal that reads back the same double, so a float keeps its exact value, including -0.
        if native_type.float_width:
            return repr(float_from_bits(payload, native_type.float_width))

        if native_type.nominal:
            return f"{self.simple(native_type)}.{self.scope.members[native_type.c_name, payload]}"

        if native_type.boolean:
            return "True" if payload else "False"

        return str(payload)

    def temporal(self, kind: str, payload: int) -> str:
        if kind == "date":
            day = date.fromordinal(payload + EPOCH)
            return f"{self.member('datetime', 'date')}({day.year}, {day.month}, {day.day})"

        if kind == "time":
            seconds, microsecond = divmod(payload, 1_000_000)
            return f"{self.member('datetime', 'time')}({seconds // 3600}, {seconds // 60 % 60}, {seconds % 60}, {microsecond})"

        if kind == "timestamp":
            instant = datetime(1970, 1, 1) + timedelta(microseconds=payload)
            return f"{self.member('datetime', 'datetime')}({instant.year}, {instant.month}, {instant.day}, {instant.hour}, {instant.minute}, {instant.second}, {instant.microsecond}, tzinfo={self.member('datetime', 'UTC')})"

        # A timedelta holds microseconds, so a part below one is floored.
        return f"{self.member('datetime', 'timedelta')}(microseconds={payload // 1_000})"

    # The lines that import the names used so far, in the order of the standard library, the packages it uses and the generated code.
    @property
    def imports(self) -> str:
        chosen: dict[str, set[str]] = {}

        for name, module in self.taken.items():
            if module:
                chosen.setdefault(module, set()).add(name)

        plain = [(module, f"import {module}") for module in self.modules]
        named = [(module, f"from {module} import {', '.join(sorted(names))}") for module, names in chosen.items()]
        groups: dict[int, list[str]] = {}

        for rows in (sorted(plain), sorted(named)):
            for module, line in rows:
                groups.setdefault(self.group(module), []).append(line)

        return "\n\n".join("\n".join(lines) for _, lines in sorted(groups.items()))

    @property
    def late_imports(self) -> str:
        return "\n".join(f"import {module}" for module in sorted(self.late))

    def group(self, module: str) -> int:
        if module in {"abc", "builtins", "collections.abc", "dataclasses", "datetime", "enum", "typing", "uuid"}:
            return 0

        return 1 if module.startswith("polyglue_support.") else 2

    # A Python name that no keyword blocks and the generated package does not use itself.
    @staticmethod
    def file(stem: str) -> str:
        return f"{stem}_type" if keyword.iskeyword(stem) or stem == "internal" else stem
