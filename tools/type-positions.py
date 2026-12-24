import argparse
import sys
from pathlib import Path

SHARED = """
enum Color { Red = 0, Blue = 1 }
flags Access { Read = 1, Write = 2 }
record Point { x: int32; y: float64; }
record Row { b: bytes; }
record Holder { node: Node; undo: Undo; photo: DataRef; }
variant Shape { Dot: Point; Named: string; Tagged: optional<list<string>>; Empty; }
interface Node +cpp { name(): string; }
interface Plugin { name(): string; }
interface Watcher +{host} { name(): string; }
callback Undo(): void;
callback Pick(node: Node): optional<string>;
"""

VALUES = {
    "Bool": "bool",
    "Int32": "int32",
    "Uint8": "uint8",
    "Int64": "int64",
    "Uint64": "uint64",
    "Float32": "float32",
    "Float64": "float64",
    "Text": "string",
    "Bytes": "bytes",
    "Date": "date",
    "Timestamp": "timestamp",
    "Duration": "duration",
    "Uuid": "uuid",
    "Color": "Color",
    "Access": "Access",
    "Point": "Point",
    "Row": "Row",
    "Shape": "Shape",
    "Doubles": "array<float64>",
    "Switches": "array<bool>",
    "Numbers": "list<int32>",
    "Wides": "list<int64>",
    "Texts": "list<string>",
    "Blobs": "list<bytes>",
    "Colors": "list<Color>",
    "Points": "list<Point>",
    "Rows": "list<Row>",
    "Shapes": "list<Shape>",
    "Uuids": "list<uuid>",
    "Gaps": "list<optional<int32>>",
    "Grids": "list<list<string>>",
    "TextSet": "set<string>",
    "UuidSet": "set<uuid>",
    "WideSet": "set<int64>",
    "Counts": "map<string, int32>",
    "RowMap": "map<uuid, Row>",
    "Boards": "list<map<int32, string>>",
    "MaybeInt": "optional<int32>",
    "MaybeText": "optional<string>",
    "MaybeBytes": "optional<bytes>",
    "MaybePoint": "optional<Point>",
    "MaybeRow": "optional<Row>",
    "MaybeUuid": "optional<uuid>",
    "MaybeTexts": "optional<list<string>>",
    "MaybeRows": "optional<list<Row>>",
    "MaybeSet": "optional<set<string>>",
}

REFERENCES = {"Node": "Node", "Plugin": "Plugin", "Photo": "DataRef", "Holder": "Holder", "MaybeNode": "optional<Node>", "Nodes": "list<Node>", "Photos": "list<DataRef>", "NodeMap": "map<string, Node>", "Holders": "list<Holder>", "Weak": "WeakRef<Node>", "WeakPlugin": "WeakRef<Plugin>"}

CALLBACKS = {"Undo": "Undo", "Pick": "Pick", "MaybeUndo": "optional<Undo>", "Undos": "list<Undo>", "UndoMap": "map<string, Undo>"}

RESULTS = {"Outcome": "Result<int32, string>", "Done": "Result<void, Color>", "Loaded": "Result<list<Row>, string>", "Opened": "Result<Node, string>", "MaybeOutcome": "optional<Result<int32, string>>", "Outcomes": "list<Result<string, Color>>"}

# The Dart type of each representation an app type may convert to. A representation the module declares keeps its own name.
REPRESENTATIONS = {
    "bool": "bool",
    "int32": "int",
    "uint8": "int",
    "int64": "BigInt",
    "uint64": "BigInt",
    "float32": "double",
    "float64": "double",
    "string": "String",
    "bytes": "Uint8List",
    "date": "PolyGlueDate",
    "timestamp": "PolyGlueTimestamp",
    "duration": "PolyGlueDuration",
    "uuid": "PolyGlueUuid",
    "Color": "Color",
    "Access": "Access",
    "Point": "Point",
    "Row": "Row",
    "Shape": "Shape",
}

CONTAINERS = {"": "{name}", "Maybe": "optional<{name}>", "Many": "list<{name}>", "Named": "map<string, {name}>", "Outcome": "Result<{name}, {name}>"}

DESCRIPTOR = """schema_version: 1
name: {name}
version: 1.0.0
representation: {representation}
semantics: value
ownership: value
targets:
  cpp: {{expose_representation: true}}
  wasm: {{expose_representation: true}}
  dart:
    type: {name}
    imports: [package:{app}/app_types.dart]
    adapter: {{type: {name}Adapter, imports: [package:{app}/adapters.dart], to_representation: toRepresentation, from_representation: fromRepresentation}}
"""


def adapted_name(representation: str) -> str:
    return f"App{representation.capitalize()}"


# The types of an app and their adapters, one for each representation, in the package that the generated code depends on.
def write_app(folder: Path, module: str) -> list[str]:
    app = f"{module}_app"
    library = folder / "app/lib"
    library.mkdir(parents=True, exist_ok=True)
    types = []
    adapters = ["// ignore_for_file: unused_import", "import 'dart:typed_data';", "", f"import 'package:{module}/{module}.dart';", "", "import 'app_types.dart';"]
    descriptors = []

    for representation, dart_type in REPRESENTATIONS.items():
        name = adapted_name(representation)
        declared = representation[0].isupper()
        types.append(f"class {name} {{\n  const {name}(this.value);\n\n  final Object value;\n}}\n")
        adapters.append(f"\nclass {name}Adapter {{\n  static {dart_type} toRepresentation({name} value) => value.value as {dart_type};\n\n  static {name} fromRepresentation({dart_type} value) => {name}(value);\n}}")
        descriptor = f"app-{representation.lower()}.yaml"
        (folder / descriptor).write_text(DESCRIPTOR.format(name=name, representation=f"{module}.{representation}" if declared else representation, app=app), encoding="utf-8")
        descriptors.append(descriptor)

    (folder / "app/pubspec.yaml").write_text(f"name: {app}\nenvironment:\n  sdk: ^3.12.0\ndependencies:\n  {module}:\n    path: ../bundle/dart\n", encoding="utf-8")
    (library / "app_types.dart").write_text("\n".join(types), encoding="utf-8")
    (library / "adapters.dart").write_text("\n".join(adapters) + "\n", encoding="utf-8")
    return descriptors


# The declarations of each module use one type in one position each, because a generated file that misses an import only fails when nothing else in the file needs it.
def modules(host: str, adapted: bool) -> dict[str, list[str]]:
    fields = {f"{prefix}{adapted_name(item)}": written.format(name=adapted_name(item)) for item in REPRESENTATIONS for prefix, written in CONTAINERS.items()} if adapted else VALUES | REFERENCES | CALLBACKS | RESULTS
    streamed = {name: written for name, written in fields.items() if not written.startswith("Result<")} if adapted else VALUES | REFERENCES
    sides = {"called": "+cpp", "implemented": f"+{host}"}
    values = [f"record {name}Field {{ item: {written}; }}" for name, written in fields.items()] + [f"variant {name}Case {{ Some: {written}; Nothing; }}" for name, written in fields.items()]
    callbacks = [f"callback {name}Input(item: {written}): void;" for name, written in fields.items()] + [f"callback {name}Output(): {written};" for name, written in fields.items()]
    written_modules = {"values": values, "callbacks": callbacks}

    for modifier in ("", "async "):
        suffix = "-async" if modifier else ""

        for side, marker in sides.items():
            arguments = [f"interface {name}Argument {marker} {{ {modifier}take(item: {written}): void; }}" for name, written in fields.items()]
            results = [f"interface {name}Output {marker} {{ {modifier}make(): {written}; }}" for name, written in fields.items()]
            streams = [f"interface {name}Stream {marker} {{ {modifier}follow(): Stream<{written}>; }}" for name, written in streamed.items()]
            written_modules[f"{side}{suffix}"] = arguments + results + streams

        arguments = [f"interface {name}Argument +cpp {{ static {modifier}take(item: {written}): void; }}" for name, written in fields.items()]
        results = [f"interface {name}Output +cpp {{ static {modifier}make(): {written}; }}" for name, written in fields.items()]
        streams = [f"interface {name}Stream +cpp {{ static {modifier}follow(): Stream<{written}>; }}" for name, written in streamed.items()]
        written_modules[f"statics{suffix}"] = arguments + results + streams

    # An interface both sides implement declares its statics on a type of its own file, apart from the adapter that calls them.
    shared = [f"interface {name}Argument +cpp +{host} {{ static take(item: {written}): void; }}" for name, written in fields.items()]
    shared += [f"interface {name}Output +cpp +{host} {{ static make(): {written}; }}" for name, written in fields.items()]
    written_modules["statics-shared"] = shared

    return written_modules


def main() -> int:
    parser = argparse.ArgumentParser(description="Write IDL modules that use every type alone in every position, so a check can prove that each generated file compiles on its own.")
    parser.add_argument("output", type=Path)
    parser.add_argument("--host", default="dart", help="The marker of the language that implements the interfaces the modules call back.")
    parser.add_argument("--web", action="store_true", help="Declare the targets of Dart Web, whose files convert the values of a callback where a record holds it.")
    parser.add_argument("--adapted", action="store_true", help="Use a type of a Dart app over each representation in place of the types of the IDL.")
    arguments = parser.parse_args()
    written_modules = modules(arguments.host, arguments.adapted)
    shared = SHARED.lstrip().replace("{host}", arguments.host)

    for name, lines in written_modules.items():
        folder = arguments.output / name
        folder.mkdir(parents=True, exist_ok=True)
        (folder / "positions.idl").write_text(shared + "\n" + "\n".join(lines) + "\n", encoding="utf-8")
        module = name.replace("-", "_")
        settings = [*(["web: true"] if arguments.web else []), *(["implementations: app/lib/adapters.dart"] if arguments.adapted else [])]
        targets = "targets:\n  cpp: {}\n  wasm: {}\n  dart:\n" + "".join(f"    {setting}\n" for setting in settings) if settings else ""
        external = f"external_types: [{', '.join(write_app(folder, module))}]\n" if arguments.adapted else ""
        (folder / "module.yaml").write_text(f"module:\n  name: {module}\nsources: [positions.idl]\n{external}{targets}", encoding="utf-8")

    print(f"Wrote {sum(map(len, written_modules.values()))} positions in {len(written_modules)} modules")
    return 0


if __name__ == "__main__":
    sys.exit(main())
