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


# The declarations of each module use one type in one position each, because a generated file that misses an import only fails when nothing else in the file needs it.
def modules(host: str) -> dict[str, list[str]]:
    fields = VALUES | REFERENCES | CALLBACKS | RESULTS
    streamed = VALUES | REFERENCES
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
    arguments = parser.parse_args()
    targets = "targets:\n  wasm: {}\n  dart:\n    web: true\n" if arguments.web else ""
    written_modules = modules(arguments.host)
    shared = SHARED.lstrip().replace("{host}", arguments.host)

    for name, lines in written_modules.items():
        folder = arguments.output / name
        folder.mkdir(parents=True, exist_ok=True)
        (folder / "positions.idl").write_text(shared + "\n" + "\n".join(lines) + "\n", encoding="utf-8")
        (folder / "module.yaml").write_text(f"module:\n  name: {name.replace('-', '_')}\nsources: [positions.idl]\n{targets}", encoding="utf-8")

    print(f"Wrote {sum(map(len, written_modules.values()))} positions in {len(written_modules)} modules")
    return 0


if __name__ == "__main__":
    sys.exit(main())
