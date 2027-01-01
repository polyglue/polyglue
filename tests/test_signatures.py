import importlib.util
import io
import json
import shutil
from pathlib import Path
from typing import Self

import pytest

from polyglue.compiler import Compiler

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("signatures", ROOT / "tools" / "signatures.py")
assert SPEC is not None and SPEC.loader is not None
signatures = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(signatures)

INVENTORY = json.loads(signatures.INVENTORY.read_text(encoding="utf-8"))
OBJC_TREE = {
    "inner": [
        {"kind": "TypedefDecl", "name": "int32_t", "type": {"qualType": "int"}},
        {"kind": "TypedefDecl"},
        {"kind": "EnumDecl", "name": "AtlasTerrain", "fixedUnderlyingType": {"qualType": "int32_t"}},
        {"kind": "EnumDecl", "name": "AtlasTerrain", "fixedUnderlyingType": {"qualType": "int32_t"}, "inner": [{"kind": "SwiftNameAttr"}, {"kind": "EnumConstantDecl", "name": "AtlasTerrainLand", "inner": [{"kind": "ConstantExpr", "value": "0"}]}]},
        {"kind": "TypedefDecl", "name": "AtlasVisit", "type": {"qualType": "BOOL (^)(AtlasPlace * _Nonnull __strong, NSError * _Nullable __autoreleasing * _Nullable)"}},
        {"kind": "ObjCProtocolDecl", "name": "AtlasListener"},
        {"kind": "ObjCInterfaceDecl", "name": "AtlasSurvey", "super": {"name": "NSObject"}},
        {
            "kind": "ObjCInterfaceDecl",
            "name": "AtlasSurvey",
            "super": {"name": "NSObject"},
            "inner": [
                {"kind": "ObjCPropertyDecl", "name": "note", "nonatomic": True, "readonly": True, "copy": True, "type": {"qualType": "NSString * _Nullable"}},
                {"kind": "ObjCMethodDecl", "name": "note", "isImplicit": True, "instance": True, "returnType": {"qualType": "NSString * _Nullable"}},
                {"kind": "ObjCMethodDecl", "name": "new", "instance": False, "returnType": {"qualType": "instancetype _Nonnull"}, "inner": [{"kind": "UnavailableAttr"}]},
                {"kind": "ObjCMethodDecl", "name": "locate:column:", "instance": True, "returnType": {"qualType": "BOOL"}, "inner": [{"kind": "ParmVarDecl", "name": "row", "type": {"qualType": "int32_t"}}, {"kind": "ParmVarDecl", "name": "column", "type": {"qualType": "NSNumber * _Nullable __strong"}}]},
            ],
        },
    ]
}
OBJC_INVENTORY = {
    "objc": {
        "prefix": "Atlas",
        "groups": {
            "AtlasTerrain": ["AtlasTerrainLand = 0", "enum AtlasTerrain : int32_t"],
            "AtlasVisit": ["typedef BOOL (^)(AtlasPlace * _Nonnull, NSError * _Nullable * _Nullable)"],
            "AtlasListener": ["@protocol AtlasListener"],
            "AtlasSurvey": ["+ (instancetype _Nonnull)new NS_UNAVAILABLE", "- (BOOL)locate:(int32_t)row column:(NSNumber * _Nullable)column", "@interface AtlasSurvey : NSObject", "@property (nonatomic, readonly, copy) NSString * _Nullable note"],
        },
    }
}
DART_OUTLINE = {
    "element": {"kind": "COMPILATION_UNIT", "name": "<unit>"},
    "children": [
        {
            "element": {"kind": "CLASS", "name": "Place"},
            "children": [
                {"element": {"kind": "CONSTRUCTOR", "name": "Place", "flags": 0, "parameters": "(String name, this.row)"}},
                {"element": {"kind": "CONSTRUCTOR", "name": "Place.polyglue", "flags": 0, "parameters": "()"}},
                {"element": {"kind": "FIELD", "name": "row", "flags": 4, "returnType": "int"}},
                {"element": {"kind": "FIELD", "name": "_owner", "flags": 20, "returnType": "Object"}},
                {"element": {"kind": "GETTER", "name": "area", "flags": 0, "returnType": "BigInt?"}},
                {"element": {"kind": "GETTER", "name": "hashCode", "flags": 0, "returnType": "int"}},
                {"element": {"kind": "METHOD", "name": "find", "flags": 8, "returnType": "T", "typeParameters": "<T extends Object>", "parameters": "(int row, int column)"}},
            ],
        },
        {"element": {"kind": "ENUM", "name": "Terrain"}, "children": [{"element": {"kind": "ENUM_CONSTANT", "name": "land", "flags": 0}}, {"element": {"kind": "CONSTRUCTOR", "name": "Terrain", "flags": 0, "parameters": "(this.rawValue)"}}]},
        {"element": {"kind": "FUNCTION_TYPE_ALIAS", "name": "Visit", "aliasedType": "bool Function(Place place)"}},
    ],
}
DART_INVENTORY = {"module": "atlas", "dart": {"groups": {"Place": ["BigInt? get area", "Place(String name, int row)", "final int row", "static T find<T extends Object>(int row, int column)"], "Terrain": ["land"], "Visit": ["typedef Visit = bool Function(Place place)"]}}}


class DartServer:
    def __init__(self, package: Path) -> None:
        self.package = package

    def __enter__(self) -> Self:
        return self

    def __exit__(self, *details: object) -> None:
        pass

    def declaring_files(self, module: str, names: list[str]) -> dict[str, str]:
        return dict.fromkeys(names, "atlas.dart")

    def outlines(self, files: set[str]) -> dict[str, dict]:
        return {file: json.loads((self.package / file).read_text(encoding="utf-8")) for file in files}


class DartProcess:
    def __init__(self, *messages: dict) -> None:
        self.stdin = io.StringIO()
        self.stdout = io.StringIO("".join(json.dumps(message) + "\n" for message in messages))

    def kill(self) -> None:
        pass

    def communicate(self) -> None:
        pass


# The text a Kotlin or C# reader prints for a target that matches the inventory.
def listing(target: str, prefix: str = "") -> str:
    return "".join(f"{prefix}{group}\n" + "".join(f"    {member}\n" for member in members) for group, members in INVENTORY[target]["groups"].items())


@pytest.mark.parametrize(
    ("target", "prefix", "declared", "changed"),
    [
        ("kotlin", "sample.atlas.kotlin.", "suspend fun distance(from: Place, to: Place): Double", "fun distance(from: Place, to: Place): Double"),
        ("kotlin", "sample.atlas.kotlin.", "fun add(place: Place, note: String?): Long", "fun add(place: Place, note: String): Long"),
        ("csharp", "", "string Name(string prefix, string suffix)", "string Name(string suffix, string prefix)"),
        ("csharp", "", "long Add(Place place, string? note)", "long Add(Place place, string note)"),
    ],
)
def test_changed_kotlin_and_csharp_signatures_are_reported(monkeypatch, capsys, target, prefix, declared, changed):
    text = listing(target, prefix)
    monkeypatch.setattr(signatures, "run", lambda arguments: text)

    assert signatures.main([target, "artifact"]) == 0

    monkeypatch.setattr(signatures, "run", lambda arguments: text.replace(declared, changed))

    assert signatures.main([target, "artifact"]) == 1
    assert f"Mismatch: Survey: missing ['{declared}'], unexpected ['{changed}']" in capsys.readouterr().err


# The package is generated and imported here, so the reader runs against the real annotations.
def test_changed_python_signature_is_reported(monkeypatch, tmp_path, capsys):
    module = tmp_path / "signatures"
    shutil.copytree(ROOT / "conformance/signatures", module, ignore=shutil.ignore_patterns("generated"))
    compiler = Compiler.from_file(module / "module.yaml")
    support, _ = compiler.copy_support()
    compiler.generate("python", tmp_path / "bundle")
    packages = tmp_path / "bundle/python"
    bindings = packages / "atlas/survey.py"
    source = bindings.read_text(encoding="utf-8")
    monkeypatch.setenv("PYTHONPATH", str(support / "python"))

    assert signatures.main(["python", str(packages)]) == 0

    bindings.write_text(source.replace("def locate(self, row: int, column: int)", "def locate(self, column: int, row: int)"), encoding="utf-8")

    assert signatures.main(["python", str(packages)]) == 1
    assert "missing ['def locate(self, row: int, column: int) -> int'], unexpected ['def locate(self, column: int, row: int) -> int']" in capsys.readouterr().err


def test_changed_objective_c_signature_is_reported(monkeypatch):
    text = json.dumps(OBJC_TREE)
    monkeypatch.setattr(signatures, "run", lambda arguments: text)
    matching = signatures.objc_surface(Path("atlas-objc.h"), ["include"], OBJC_INVENTORY)

    monkeypatch.setattr(signatures, "run", lambda arguments: text.replace("NSNumber * _Nullable", "NSNumber * _Nonnull"))
    changed = signatures.objc_surface(Path("atlas-objc.h"), ["include"], OBJC_INVENTORY)
    failures = signatures.compare(OBJC_INVENTORY, "objc", changed)

    assert signatures.compare(OBJC_INVENTORY, "objc", matching) == []
    assert failures == ["AtlasSurvey: missing ['- (BOOL)locate:(int32_t)row column:(NSNumber * _Nullable)column'], unexpected ['- (BOOL)locate:(int32_t)row column:(NSNumber * _Nonnull)column']"]


def test_changed_dart_signature_is_reported(monkeypatch, tmp_path):
    monkeypatch.setattr(signatures, "DartAnalysisServer", DartServer)
    outline = tmp_path / "atlas.dart"
    outline.write_text(json.dumps(DART_OUTLINE), encoding="utf-8")
    matching = signatures.dart_surface(tmp_path, DART_INVENTORY)

    outline.write_text(json.dumps(DART_OUTLINE).replace("(int row, int column)", "(int column, int row)"), encoding="utf-8")
    failures = signatures.compare(DART_INVENTORY, "dart", signatures.dart_surface(tmp_path, DART_INVENTORY))

    assert signatures.compare(DART_INVENTORY, "dart", matching) == []
    assert failures == ["Place: missing ['static T find<T extends Object>(int row, int column)'], unexpected ['static T find<T extends Object>(int column, int row)']"]


# The names are read through the package entry, so a declaration the entry stops exporting has no file and its group is missing.
def test_dart_declarations_are_found_through_the_package_entry(monkeypatch, tmp_path):
    content = "import 'package:atlas/atlas.dart' as api;\ntypedef Probe0 = api.Place;\ntypedef Probe1 = api.Visit;\n"
    regions = [{"offset": content.index("api.Place"), "length": 3, "targets": [0]}, {"offset": content.index("Place"), "length": 5, "targets": [1]}]
    navigation = {"files": ["probe.dart", "place.dart"], "targets": [{"fileIndex": 0}, {"fileIndex": 1}], "regions": regions}
    outline = {"event": "analysis.outline", "params": {"file": "place.dart", "outline": DART_OUTLINE}}
    process = DartProcess({"event": "server.connected"}, {"id": "1"}, {"id": "2"}, {"id": "3", "result": navigation}, {"id": "4"}, {"event": "server.status"}, outline)
    monkeypatch.setattr(signatures.subprocess, "Popen", lambda *arguments, **options: process)

    with signatures.DartAnalysisServer(tmp_path) as server:
        files = server.declaring_files("atlas", ["Place", "Visit"])
        outlines = server.outlines(set(files.values()))

    assert files == {"Place": "place.dart"}
    assert outlines == {"place.dart": DART_OUTLINE}


@pytest.mark.parametrize(("messages", "message"), [((), "ended before it answered"), (({"id": "1", "error": {"message": "No such directory"}},), "analysis.setAnalysisRoots failed: No such directory")])
def test_failed_dart_analysis_server_is_reported(monkeypatch, tmp_path, messages, message):
    monkeypatch.setattr(signatures.subprocess, "Popen", lambda *arguments, **options: DartProcess(*messages))

    with pytest.raises(RuntimeError, match=message), signatures.DartAnalysisServer(tmp_path) as server:
        server.declaring_files("atlas", ["Place"])


def test_group_the_artifact_does_not_have_is_reported():
    failures = signatures.compare(DART_INVENTORY, "dart", {"Terrain": ["land"], "Visit": ["typedef Visit = bool Function(Place place)"]})

    assert failures == ["Place: missing from the dart artifact"]
