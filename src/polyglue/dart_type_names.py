import re
from collections.abc import Iterable

from polyglue.native_alias import NativeAlias
from polyglue.native_interface import NativeInterface
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.plan_renaming import rename_plan

# The public names of each support library, so a file that declares or reads a type of the same name imports the rest of the library.
SUPPORT_LIBRARIES = {
    "cancellation": {"CancellationSource", "CancellationToken"},
    "dart_attachment": {"DartAttachment"},
    "dart_bridge": {"DartAsyncCalls", "DartAsyncJobs", "DartBridge", "DartByteValues", "DartDispatch", "DartStart", "DartStreamProducers", "DartStreams", "NativeReference", "ProviderOwner"},
    "polyglue_binding": {"PolyGlueBinding"},
    "polyglue_data": {"PolyGlueData"},
    "polyglue_date": {"PolyGlueDate"},
    "polyglue_duration": {"PolyGlueDuration"},
    "polyglue_error": {"PolyGlueError", "PolyGlueErrorDetails", "PolyGlueStatus"},
    "polyglue_exchange": {"PolyGlueExchange"},
    "polyglue_inherited": {"PolyGlueInherited"},
    "polyglue_timestamp": {"PolyGlueTimestamp"},
    "polyglue_uuid": {"PolyGlueUuid"},
    "polyglue_weak_ref": {"PolyGlueWeakOpen", "PolyGlueWeakRef"},
    "record_list_codec": {"RecordListCodec", "distinctMap", "distinctSet"},
    "result": {"Result"},
    "void_result": {"VoidResult"},
    "web_cancellation": {"CancellationSource", "CancellationToken"},
    "web_bridge": {"WebBridge"},
    "web_data": {"PolyGlueData"},
    "web_reference": {"WebReference"},
    "web_weak_ref": {"PolyGlueWeakOpen", "PolyGlueWeakRef"},
}
SDK_LIBRARIES = {
    "core": {"ArgumentError", "BigInt", "Deprecated", "Future", "List", "Map", "MapEntry", "Object", "Set", "Stream", "String", "Type"},
    "ffi": {"DynamicLibrary", "Native", "Pointer", "Uint64"},
    "typed_data": {"Float32List", "Float64List", "Int16List", "Int32List", "Int8List", "Uint16List", "Uint32List", "Uint8List"},
}
# The support extensions with the methods the generated code calls on them. A file that hides one still imports it through the prefix, because its methods work without its name.
EXTENSIONS = {"DartAsyncCalls": {"invokeAsync", "invokeStaticAsync"}, "DartStreamProducers": {"writeStream"}, "DartStreams": {"readStream"}}
# The types of Dart and of the support package that a type of a module may share its name with.
SHARED_TYPES = frozenset(name for names in (*SUPPORT_LIBRARIES.values(), *SDK_LIBRARIES.values()) for name in names if name[0].isupper())
# A type that shares its name carries this mark while its files are written, so the two never mix. It ends with a letter no identifier of a module can hold.
MARK = "polyglue\ua78f"
# The prefix through which the files of such a module read the Dart or support type.
PREFIX = "polyglueNames"
LIBRARY = re.compile(r"^(?P<kind>import|export) (?P<source>'(?:dart:|package:polyglue_support/)(?P<library>\w+)(?:\.dart)?'(?: if \([^)]*\) '[^']+')?);\n", re.MULTILINE)
DIRECTIVE = re.compile(r"^(?:import|export) .*;$", re.MULTILINE)
PART = re.compile(r"^part '([^']+)';$", re.MULTILINE)
PART_OF = re.compile(r"^part of ", re.MULTILINE)
CORE = f"import 'dart:core';\nimport 'dart:core' as {PREFIX};\n"


class DartTypeNames:
    @staticmethod
    def plan(plan: NativePlan) -> NativePlan:
        return rename_plan(plan, lambda value: MARK + value.cpp_name if isinstance(value, (NativeType, NativeInterface, NativeAlias)) and value.cpp_name in SHARED_TYPES else None)

    @staticmethod
    def public(text: str) -> str:
        return text.replace(MARK, "")

    # The names a module declares itself, and the names its files read, which include the types of other modules.
    def __init__(self, declared: Iterable[str], read: Iterable[str]) -> None:
        self.declared = DartTypeNames.shared(declared)
        self.read = self.declared | DartTypeNames.shared(read)

    @staticmethod
    def shared(names: Iterable[str]) -> frozenset[str]:
        return frozenset(name.removeprefix(MARK) for name in names if name.startswith(MARK))

    # The package entry exports the types of the module, and every other file reads the Dart or support type of the same name through the prefix.
    def files(self, files: dict[str, bytes], entry: str = "") -> dict[str, bytes]:
        if not self.read:
            return files

        texts = {path: content.decode("utf-8") for path, content in files.items()}
        written = {path: self.qualify(text) for path, text in texts.items() if path.endswith(".dart") and path != entry}
        result = dict(texts)

        if entry:
            result[entry] = LIBRARY.sub(self.export, texts[entry])

        for path, (code, qualified, words) in written.items():
            # The parts of a library read what the library imports.
            parts = [written[f"{path.rpartition('/')[0]}/{name}"] for name in PART.findall(code)]
            result[path] = code if PART_OF.search(code) else self.library(code, qualified.union(*(part[1] for part in parts)), words.union(*(part[2] for part in parts)))

        return {path: DartTypeNames.public(text).encode("utf-8") for path, text in result.items()}

    # The code of one file with every shared name behind the prefix, the names it reads that way and every other word it uses.
    def qualify(self, text: str) -> tuple[str, set[str], set[str]]:
        pattern = re.compile(rf"(?P<skipped>//[^\n]*|'(?:\\.|[^'\\\n])*')|(?<![\w$])(?<!\w\.)(?P<name>{'|'.join(sorted(self.read))})(?![\w$])")
        qualified: set[str] = set()

        def qualify(match: re.Match[str]) -> str:
            if match["skipped"] is not None:
                return match[0]

            qualified.add(match["name"])
            return f"{PREFIX}.{match['name']}"

        code = pattern.sub(qualify, text)
        words = set(re.findall(r"\w+", re.sub(rf"//[^\n]*|{PREFIX}\.\w+", "", DIRECTIVE.sub("", code))))
        return code, qualified, words

    def library(self, code: str, qualified: set[str], words: set[str]) -> str:
        code = LIBRARY.sub(lambda match: self.imports(match, qualified, words), code)

        if not qualified & SDK_LIBRARIES["core"]:
            return code

        first = DIRECTIVE.search(code)
        return f"{CORE}\n{code}" if first is None else f"{code[: first.start()]}{CORE}{code[first.start() :]}"

    # A library whose every name the module takes is not exported at all.
    def export(self, match: re.Match[str]) -> str:
        names = SUPPORT_LIBRARIES.get(match["library"], set())
        hidden = names & self.declared

        if not hidden:
            return match[0]

        return f"export {match['source']} hide {', '.join(sorted(hidden))};\n" if names - hidden else ""

    # An import that brings a shared name keeps only its other names, and only when the file uses one of them.
    def imports(self, match: re.Match[str], qualified: set[str], words: set[str]) -> str:
        library = match["library"]
        support = SUPPORT_LIBRARIES.get(library, set())
        names = support or SDK_LIBRARIES.get(library, set())
        hidden = names & self.read

        if not hidden:
            return match[0]

        extended = any(not words.isdisjoint(EXTENSIONS.get(name, set())) for name in hidden)
        prefixed = f"import {match['source']} as {PREFIX};\n" if extended or names & qualified else ""
        # The operators dart:ffi adds to pointers have no name in the code.
        used = library == "ffi" or not words.isdisjoint(names - hidden)
        hiding = f" hide {', '.join(sorted(hidden))}" if support else ""
        return (f"import {match['source']}{hiding};\n" if used else "") + prefixed
