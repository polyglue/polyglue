import re
from collections.abc import Iterable

from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.objc_names import METHOD_FAMILY, objc_parameters
from polyglue.objc_types import ObjcTypes
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# A selector keyword is an Objective-C identifier.
SELECTOR_PART = re.compile(r"[A-Za-z][A-Za-z0-9]*")
NULLABILITY = re.compile(r"\bnullable |\b_Nullable_result |(?<=\*)_(?:Nullable|Nonnull) ?|\b_Nullable ")
ERROR = "NSError **"


# The methods and the blocks of one module.
class ObjcMethods:
    def __init__(self, types: ObjcTypes, swift_names: bool) -> None:
        self.types = types
        self.swift_names = swift_names

    # The keywords of a method: its name, the names of its arguments, then the result and the error, or the completion block of an async operation. @objc.selector replaces them with the same number of keywords.
    def keywords(self, operation: NativeOperation) -> list[str]:
        return operation.selector.split(":")[:-1] if operation.selector else self.default_keywords(operation)

    def default_keywords(self, operation: NativeOperation) -> list[str]:
        name = operation.cpp_name
        parts = [name, *(argument.cpp_name for argument in operation.arguments[1:])] if operation.arguments else []
        ending = ["completion"] if operation.asynchronous else [*(("result",) if self.writes(operation) else ()), "error"]
        return [*parts, *ending] if parts else [f"{name}With{ending[0].capitalize()}", *ending[1:]]

    # Starts an async operation that its caller can cancel.
    def start_keywords(self, operation: NativeOperation) -> list[str]:
        first, *others = self.default_keywords(operation)
        return [f"start{first[:1].upper()}{first[1:]}", *others]

    @staticmethod
    def selector(keywords: Iterable[str]) -> str:
        return "".join(f"{keyword}:" for keyword in keywords)

    # Whether an operation writes its result through a pointer. An object is returned instead, and nil means that the call failed.
    def writes(self, operation: NativeOperation) -> bool:
        return operation.result.c_name != "void" and not self.types.returns_object(operation.result)

    def check_selector(self, operation: NativeOperation, span: SourceSpan) -> None:
        if not operation.selector:
            return

        expected = len(self.default_keywords(operation))
        parts = operation.selector.split(":")

        if not operation.selector.endswith(":") or len(parts) - 1 != expected or any(SELECTOR_PART.fullmatch(part) is None for part in parts[:-1]):
            raise SemanticError("OBJC_SELECTOR", f"@objc.selector for {operation.logical_name} must have {expected} keywords, each ending with a colon: {operation.selector}", span)

    # Whether ARC reads from the name of a method that its caller owns the returned object. A method that returns no object has no owner to name, except an init method, which must return one.
    def gives_ownership(self, operation: NativeOperation) -> bool:
        family = METHOD_FAMILY.match(self.keywords(operation)[0])
        return family is not None and (family[1] == "init" or (not operation.asynchronous and self.types.returns_object(operation.result)))

    def parameters(self, operation: NativeOperation) -> list[tuple[str, str]]:
        names = objc_parameters(argument.cpp_name for argument in operation.arguments)
        parameters = [(self.types.parameter(argument.type), name) for argument, name in zip(operation.arguments, names, strict=True)]

        if operation.asynchronous:
            return [*parameters, (self.completion(operation), "completion")]

        output = [(self.types.output(operation.result), "result")] if self.writes(operation) else []
        return [*parameters, *output, (ERROR, "error")]

    def arguments(self, operation: NativeOperation) -> str:
        return ", ".join(name for _, name in self.parameters(operation))

    # An object is nil when the operation fails, and an optional result can be nil when it succeeds too, which Swift needs to know.
    def completion(self, operation: NativeOperation) -> str:
        result = operation.result

        if result.c_name == "void":
            return "void (^)(NSError *_Nullable error)"

        nullability = "_Nullable_result " if result.optional_payload is not None else "_Nullable " if self.types.is_object(result) else ""
        return f"void (^)({self.types.variable(result, f'{nullability}result')}, NSError *_Nullable error)"

    def declaration(self, operation: NativeOperation, static: bool = False) -> str:
        result = "void" if operation.asynchronous else f"nullable {self.types.type(operation.result)}" if self.types.returns_object(operation.result) else "BOOL"
        return self.method(static, result, self.keywords(operation), operation)

    def start_declaration(self, operation: NativeOperation, static: bool = False) -> str:
        return self.method(static, "PolyGlueAsyncCall *", self.start_keywords(operation), operation)

    def method(self, static: bool, result: str, keywords: list[str], operation: NativeOperation) -> str:
        parts = " ".join(f"{keyword}:({spelled}){name}" for keyword, (spelled, name) in zip(keywords, self.parameters(operation), strict=True))
        return f"{'+' if static else '-'} ({result}){parts}"

    # A definition repeats its declaration without the nullability, which only a header states.
    @staticmethod
    def definition(declaration: str) -> str:
        return NULLABILITY.sub("", declaration)

    # The names for Swift, which its importer finds by itself unless a word of a name repeats a type or needs the text of the IDL.
    def imported(self, interface: NativeInterface, operation: NativeOperation, static: bool = False) -> str:
        if not self.swift_names or self.plain(interface, operation, static):
            return ""

        labels = ["_", *(argument.cpp_name for argument in operation.arguments[1:])] if operation.arguments else []
        called = f"{operation.cpp_name}({''.join(f'{label}:' for label in labels)}"

        if operation.asynchronous:
            return f" NS_SWIFT_NAME({called}completion:)) NS_SWIFT_ASYNC_NAME({called}))"

        return f" NS_SWIFT_NAME({called}{'result:' if self.writes(operation) else ''}))"

    def start_imported(self, operation: NativeOperation) -> str:
        first, *others = self.start_keywords(operation)
        labels = ["_", *others] if operation.arguments else ["completion"]
        return f" NS_SWIFT_NAME({first.removesuffix('WithCompletion')}({''.join(f'{label}:' for label in labels)}))" if self.swift_names else ""

    # The importer drops a word that repeats the type of its argument and splits a name at a preposition. One word stays as it is, except where a static operation has the name of its class, which Swift reads as an initializer.
    def plain(self, interface: NativeInterface, operation: NativeOperation, static: bool) -> bool:
        words = [operation.cpp_name, *(argument.cpp_name for argument in operation.arguments[1:] if self.types.is_object(argument.type))]
        named = static and interface.cpp_name.lower().endswith(operation.cpp_name.lower())
        return all(word.islower() for word in words) and not named and not operation.selector and not (self.writes(operation) and not operation.arguments)

    # The type of the blocks of a callback, which mirror a method.
    def block(self, callback: NativeInterface) -> str:
        operation = callback.operations[0]
        result = "void" if operation.asynchronous else self.block_parameter(f"nullable {self.types.type(operation.result)}", "").rstrip() if self.types.returns_object(operation.result) else "BOOL"
        return f"{result} (^{self.types.interface_name(callback)})({', '.join(self.block_parameter(spelled, name) for spelled, name in self.parameters(operation))})"

    # A parameter of a block has its nullability after its type and its name inside a block type.
    @staticmethod
    def block_parameter(spelled: str, name: str) -> str:
        if "(^)" in spelled:
            return spelled.replace("(^)", f"(^{name})")

        if spelled.startswith("nullable "):
            spelled = f"{spelled.removeprefix('nullable ')}{'' if spelled.endswith('*') else ' '}_Nullable"

        return f"{spelled}{'' if spelled.endswith('*') else ' '}{name}"
