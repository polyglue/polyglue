import json
import re
from pathlib import Path

import pytest
from native_headers import read_api
from objc_output import objc_files, objc_text
from swift_output import swift_text

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError
from polyglue.source_config import analyze_source_config

IDL = """record GeoPointValue {
    latitude: float64;
    longitude: float64;
}

record Box<T> {
    value: T;
}

interface Tracker +cpp {
    static create(): Tracker;
    count(): int32;
}
"""

CPP_TARGET = """  cpp:
    type: app::maps::GeoPoint
    includes: [app/maps/geo-point.hpp]
    adapter:
      type: app::maps::GeoPointAdapter
      includes: [geo-point-adapter.hpp]
      to_representation: toRepresentation
      from_representation: fromRepresentation
"""

EXPOSED_CPP = "  cpp: {expose_representation: true}\n"

KOTLIN_TARGET = """  kotlin:
    type: com.app.maps.GeoPoint
    imports: [com.app.maps.GeoPoint, com.app.maps.GeoPointAdapter]
    adapter:
      type: com.app.maps.GeoPointAdapter
      to_representation: toRepresentation
      from_representation: fromRepresentation
"""

DESCRIPTOR = f"""schema_version: 1
name: GeoPoint
version: "1.0.0"
representation: geo.GeoPointValue
semantics: value
ownership: value
targets:
{CPP_TARGET}{KOTLIN_TARGET}"""


def write_module(root: Path, descriptors: dict[str, str], *, targets: str = "targets:\n  cpp: {}\n  kotlin: {}\n", listed: list[str] | None = None) -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "geo.idl").write_text(IDL, encoding="utf-8")

    for name, text in descriptors.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    paths = list(descriptors) if listed is None else listed
    config = root / "module.yaml"
    config.write_text(f"module: {{name: geo}}\nsources: [geo.idl]\nexternal_types: {json.dumps(paths)}\n{targets}", encoding="utf-8")
    return config


def descriptor(**changes: str) -> str:
    text = DESCRIPTOR

    for old, new in changes.items():
        text = text.replace(old, new)

    return text


def test_a_descriptor_is_recorded_in_the_manifest_and_its_content_drives_regeneration(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    manifest = json.loads((output / "polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]["geo"]["cpp"]
    entry = manifest["external_types"]["GeoPoint"]

    assert entry["version"] == "1.0.0" and entry["representation"] == "geo.GeoPointValue" and entry["semantics"] == "value" and entry["ownership"] == "value"
    assert entry["descriptor"] == "types/geo-point.yaml" and len(entry["sha256"]) == 64

    (tmp_path / "geo/types/geo-point.yaml").write_text(DESCRIPTOR.replace('"1.0.0"', '"1.1.0"'), encoding="utf-8")
    Compiler.from_file(config).generate("cpp", output, overwrite_owned=True)
    regenerated = json.loads((output / "polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]["geo"]["cpp"]

    assert regenerated["external_types"]["GeoPoint"]["version"] == "1.1.0"
    assert regenerated["input_fingerprint"] != manifest["input_fingerprint"]


def test_a_module_without_descriptors_records_no_external_types(tmp_path):
    config = write_module(tmp_path / "geo", {})
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)

    assert json.loads((output / "polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]["geo"]["cpp"]["external_types"] == {}


def test_a_resource_maps_to_an_interface_and_a_scalar_backed_value_exposes_its_representation(tmp_path):
    resource = descriptor(**{"name: GeoPoint": "name: TrackerHandle", "geo.GeoPointValue": "geo.Tracker", "semantics: value": "semantics: resource", "ownership: value": "ownership: owned"})
    scalar = 'schema_version: 1\nname: Celsius\nversion: "2.0.0"\nrepresentation: float64\nsemantics: value\nownership: value\ntargets:\n  cpp: {expose_representation: true}\n  kotlin: {expose_representation: true}\n'
    config = write_module(tmp_path / "geo", {"types/tracker.yaml": resource, "types/celsius.yaml": scalar})
    output = tmp_path / "out"

    Compiler.from_file(config).generate("kotlin", output)
    recorded = json.loads((output / "polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]["geo"]["kotlin"]["external_types"]

    assert {name: (entry["representation"], entry["ownership"]) for name, entry in recorded.items()} == {"Celsius": ("float64", "value"), "TrackerHandle": ("geo.Tracker", "owned")}


# The modules of the app live outside the generated folders, so a script reaches them by a relative path that climbs.
def test_a_javascript_import_can_climb_out_of_the_generated_folder(tmp_path):
    mapping = "schema_version: 1\nname: Celsius\nversion: 1.0.0\nrepresentation: float64\nsemantics: value\nownership: value\ntargets:\n  wasm: {type: Celsius, imports: [PATH], adapter: {type: CelsiusAdapter, imports: [../../app/celsius-adapter.mjs], to_representation: encode, from_representation: decode}}\n"
    (tmp_path / "module.yaml").write_text("module: {name: weather}\nsources: [weather.idl]\nexternal_types: [celsius.yaml]\ntargets: {wasm: {}}\n", encoding="utf-8")
    (tmp_path / "weather.idl").write_text("record Report { low: Celsius; }", encoding="utf-8")
    (tmp_path / "celsius.yaml").write_text(mapping.replace("PATH", "../../app/celsius.mjs"), encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate("wasm", tmp_path / "out")

    assert 'from "../../app/celsius-adapter.mjs"' in (tmp_path / "out/js/weather.mjs").read_text(encoding="utf-8")

    (tmp_path / "celsius.yaml").write_text(mapping.replace("PATH", "'../a.mjs\"; alert(1); \"'"), encoding="utf-8")

    with pytest.raises(SemanticError, match="targets.wasm.imports has a reference that is not a plain relative header or import"):
        Compiler.from_file(tmp_path / "module.yaml").generate("wasm", tmp_path / "out")


# Each descriptor breaks one rule of schema 1.
INVALID_DESCRIPTORS = [
    (descriptor(**{"schema_version: 1": "schema_version: 2"}), "CONFIG_VALUE", "schema_version must be 1"),
    (descriptor(**{"schema_version: 1": "schema_version: true"}), "CONFIG_VALUE", "schema_version must be 1"),
    (descriptor(**{"semantics: value\n": ""}), "CONFIG_VALUE", "needs semantics"),
    (descriptor(**{"name: GeoPoint": "name: geoPoint"}), "CONFIG_VALUE", "PascalCase"),
    (descriptor(**{'"1.0.0"': '"1.0"'}), "CONFIG_VALUE", "MAJOR.MINOR.PATCH"),
    (descriptor(**{"semantics: value": "semantics: shared"}), "CONFIG_VALUE", "value or resource"),
    (descriptor(**{"ownership: value": "ownership: owned"}), "CONFIG_VALUE", "ownership of a value type must be value"),
    (descriptor(**{"schema_version: 1": "schema_version: 1\nhash: true"}), "CONFIG_UNKNOWN_KEY", "hash"),
    (descriptor(**{"  cpp:\n    type: app::maps::GeoPoint": "  cpp:\n    expose_representation: true\n    type: app::maps::GeoPoint"}), "CONFIG_VALUE", "must be true and the only key"),
    (descriptor(**{"  kotlin:\n": "  kotlin:\n    expose_representation: false\n"}), "CONFIG_VALUE", "must be true and the only key"),
    (descriptor(**{"    type: app::maps::GeoPoint\n": ""}), "CONFIG_VALUE", "needs type and adapter"),
    (descriptor(**{"      from_representation: fromRepresentation\n  kotlin": "  kotlin"}), "CONFIG_VALUE", "needs from_representation"),
    (descriptor(**{"to_representation: toRepresentation\n      from_representation: fromRepresentation\n  kotlin": "to_representation: to-value\n      from_representation: fromRepresentation\n  kotlin"}), "CONFIG_VALUE", "not an identifier: to-value"),
    (descriptor(**{"type: app::maps::GeoPoint": "type: app::maps::GeoPoint<int>"}), "CONFIG_VALUE", "plain identifiers"),
    (descriptor(**{"includes: [app/maps/geo-point.hpp]": "includes: [../geo-point.hpp]"}), "CONFIG_VALUE", "../geo-point.hpp"),
    (descriptor(**{"includes: [geo-point-adapter.hpp]": "includes: [/usr/include/geo.hpp]"}), "CONFIG_VALUE", "/usr/include/geo.hpp"),
    (descriptor(**{"    imports: [com.app.maps.GeoPoint, com.app.maps.GeoPointAdapter]": "    includes: [geo.h]"}), "CONFIG_UNKNOWN_KEY", "includes"),
    (descriptor(**{"  kotlin:": "  rust:"}), "CONFIG_UNKNOWN_KEY", "rust"),
    (descriptor(**{"  kotlin:\n": "  kotlin_unused:\n"}), "CONFIG_UNKNOWN_KEY", "kotlin_unused"),
]


@pytest.mark.parametrize(("text", "code", "message"), INVALID_DESCRIPTORS)
def test_descriptor_schema_rejects_each_invalid_field(tmp_path, text, code, message):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": text})

    with pytest.raises(SemanticError, match=message) as raised:
        analyze_source_config(config)

    assert raised.value.code == code
    assert raised.value.span.source_name.endswith("types/geo-point.yaml")


@pytest.mark.parametrize(("representation", "semantics"), [("other.GeoPointValue", "value"), ("geo.Missing", "value"), ("geo.Tracker", "value"), ("geo.Box", "value"), ("GeoPointValue", "value"), ("void", "value"), ("geo.GeoPointValue", "resource"), ("int32", "resource")])
def test_representation_must_be_a_matching_type_of_the_same_module(tmp_path, representation, semantics):
    ownership = "value" if semantics == "value" else "owned"
    text = descriptor(**{"geo.GeoPointValue": representation, "semantics: value": f"semantics: {semantics}", "ownership: value": f"ownership: {ownership}"})
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": text})

    with pytest.raises(SemanticError, match="representation of external type GeoPoint") as raised:
        analyze_source_config(config)

    assert raised.value.code == "EXTERNAL_TYPE_REPRESENTATION"


def test_a_type_name_is_unique_among_descriptors_and_declarations(tmp_path):
    config = write_module(tmp_path / "twice", {"types/a.yaml": DESCRIPTOR, "types/b.yaml": DESCRIPTOR})

    with pytest.raises(SemanticError, match="also described by types/a.yaml") as raised:
        analyze_source_config(config)

    assert raised.value.code == "EXTERNAL_TYPE_DUPLICATE"

    config = write_module(tmp_path / "declared", {"types/a.yaml": descriptor(**{"name: GeoPoint": "name: Tracker"})})

    with pytest.raises(SemanticError, match="name of a declaration of module geo") as raised:
        analyze_source_config(config)

    assert raised.value.code == "EXTERNAL_TYPE_DUPLICATE"


def test_every_declared_and_generated_target_needs_a_mapping(tmp_path):
    config = write_module(tmp_path / "declared", {"types/geo-point.yaml": DESCRIPTOR}, targets="targets:\n  cpp: {}\n  swift: {}\n")

    with pytest.raises(SemanticError, match="no mapping for the declared target swift") as raised:
        analyze_source_config(config)

    assert raised.value.code == "EXTERNAL_TYPE_TARGET"

    config = write_module(tmp_path / "generated", {"types/geo-point.yaml": DESCRIPTOR}, targets="")

    with pytest.raises(SemanticError, match="no mapping for the target dart") as raised:
        Compiler.from_file(config).generate("dart", tmp_path / "out")

    assert raised.value.code == "EXTERNAL_TYPE_TARGET"
    assert not (tmp_path / "out").exists()


@pytest.mark.parametrize("listed", [["types"], ["../outside.yaml"], ["types/missing.yaml"]])
def test_a_descriptor_path_names_a_file_inside_the_module(tmp_path, listed):
    (tmp_path / "outside.yaml").write_text(DESCRIPTOR, encoding="utf-8")
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR}, listed=listed)

    with pytest.raises(SemanticError) as raised:
        analyze_source_config(config)

    assert raised.value.code == "CONFIG_PATH"


def test_descriptors_are_data_and_reject_yaml_tags(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": "!!python/object:os.system\nname: GeoPoint\n"})

    with pytest.raises(SemanticError) as raised:
        analyze_source_config(config)

    assert raised.value.code in {"CONFIG_SYNTAX", "CONFIG_TYPE"}


EXPOSED = 'schema_version: 1\nname: GeoPoint\nversion: "1.0.0"\nrepresentation: geo.GeoPointValue\nsemantics: value\nownership: value\ntargets:\n  cpp: {expose_representation: true}\n  kotlin: {expose_representation: true}\n'

USES = """
interface Locations +cpp {
    static create(): Locations;
    current(): GeoPoint;
    history(): list<geo.GeoPoint>;
    find(point: optional<GeoPoint>): Result<GeoPoint, string>;
}

record Visit {
    point: GeoPoint;
    box: Box<GeoPoint>;
}
"""


def test_an_exposed_external_type_generates_as_its_representation_in_every_position(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": EXPOSED})
    (tmp_path / "geo/geo.idl").write_text(IDL + USES, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    header = read_api(output, "geo", "cpp")

    assert "virtual GeoPointValue current() = 0;" in header
    assert "std::vector<GeoPointValue> history()" in header
    assert "find(std::optional<GeoPointValue> point)" in header
    assert "GeoPointValue point;" in header and "Box<GeoPointValue> box;" in header
    assert not (output / "bridge/common/geo/GeoPoint.hpp").exists()


def test_another_module_imports_an_external_type_with_an_alias_and_names_it_qualified(tmp_path):
    write_module(tmp_path / "geo", {"types/geo-point.yaml": EXPOSED}, targets="targets:\n  cpp: {}\n  kotlin: {}\n")
    app = tmp_path / "app"
    app.mkdir()
    (app / "app.idl").write_text("import geo.GeoPoint as Place;\n\nrecord GeoPoint {\n    label: string;\n}\n\nrecord Trip {\n    start: Place;\n    end: geo.GeoPoint;\n    note: GeoPoint;\n}\n", encoding="utf-8")
    config = app / "module.yaml"
    config.write_text("module: {name: app}\nsources: [app.idl]\ndependencies:\n  geo: {path: ../geo/module.yaml}\ntargets:\n  cpp: {}\n", encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    header = read_api(output, "app", "cpp")

    assert "geo::GeoPointValue start;" in header and "geo::GeoPointValue end;" in header and "    GeoPoint note;" in header


ADAPTED_USE = """
interface Locations +cpp {
    static create(): Locations;
    current(): GeoPoint;
    move(point: GeoPoint, meters: float64): GeoPoint;
    async last(): GeoPoint;
}
"""


# C++ code names the type of the app, C code its representation, and the bridge the adapter between the two.
def test_a_cpp_adapter_converts_a_type_in_every_position(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + "  c: {expose_representation: true}\n"}, targets="targets:\n  c: {}\n  cpp: {}\n  kotlin: {}\n")
    use = """
callback Moved(point: GeoPoint): optional<GeoPoint>;

record Visit {
    name: string;
    point: GeoPoint;
    box: Box<GeoPoint>;
}

variant Found {
    Place: GeoPoint;
    Nothing;
}

record Plain {
    point: GeoPointValue;
}

interface Trails {
    check(points: map<string, GeoPoint>, all: list<GeoPoint>): Result<GeoPoint, string>;
    watch(moved: Moved): Stream<GeoPoint>;
}
"""
    (tmp_path / "geo/geo.idl").write_text(IDL + ADAPTED_USE + use, encoding="utf-8")
    output = tmp_path / "out"
    names = Compiler.from_file(config).generate("c", output)
    files = {name: (output / name).read_text(encoding="utf-8") for name in names}
    locations = files["cpp/geo/Locations.hpp"]

    assert "virtual app::maps::GeoPoint move(app::maps::GeoPoint point, double meters) = 0;" in locations and "polyglue::Future<app::maps::GeoPoint> last();" in locations
    assert "#include <app/maps/geo-point.hpp>" in locations and "geo-point-adapter.hpp" not in locations and "GeoPointValue" not in locations
    assert "check(std::map<std::string, app::maps::GeoPoint> points, std::vector<app::maps::GeoPoint> all) = 0;" in files["cpp/geo/Trails.hpp"]
    assert "virtual polyglue::StreamSource<app::maps::GeoPoint> watch(Moved moved) = 0;" in files["cpp/geo/Trails.hpp"]
    assert "std::function<std::optional<app::maps::GeoPoint>(app::maps::GeoPoint)>" in files["cpp/geo/Moved.hpp"]

    # PolyGlue cannot see how the type of the app compares, so a record that holds it has no comparison.
    assert "Box<app::maps::GeoPoint> box;" in files["cpp/geo/Visit.hpp"] and "operator==" not in files["cpp/geo/Visit.hpp"] + files["cpp/geo/Found.hpp"] and "operator==" in files["cpp/geo/Plain.hpp"]

    # One description converts the type everywhere.
    adapter = files["bridge/common/geo/module-types.hpp"]
    assert "struct polyglue::bridge::External<app::maps::GeoPoint> : Adapter<app::maps::GeoPoint, geo::GeoPointValue, &app::maps::GeoPointAdapter::toRepresentation, &app::maps::GeoPointAdapter::fromRepresentation> {};" in adapter
    assert "#include <geo-point-adapter.hpp>" in adapter and "#include <geo/GeoPointValue.hpp>" in adapter

    # C passes the representation, and the files that implement its API include the adapter.
    assert "geo_geo_point_value point, double meters, geo_geo_point_value *result" in files["c/geo/locations.h"]
    assert "struct polyglue::c::Convert<geo::Box<app::maps::GeoPoint>>" in files["c/internal/geo/module-types.hpp"]
    assert all("#include <bridge/common/geo/module-types.hpp>" in files[f"c/internal/geo/{name}"] for name in ("locations.cpp", "moved.cpp", "module-types.hpp"))


# The adapter of an imported type stays with the module that owns the type.
def test_an_importing_module_uses_the_cpp_adapter_of_the_owner(tmp_path):
    config = write_importer(tmp_path, DESCRIPTOR + "  c: {expose_representation: true}\n", "cpp")
    names = Compiler.from_file(config).generate("c", tmp_path / "out")
    road = (tmp_path / "out/cpp/roads/Road.hpp").read_text(encoding="utf-8")

    assert "geo::Span span;" in road and "operator==" not in road
    assert "#include <c/internal/geo/module-types.hpp>" in (tmp_path / "out/c/internal/roads/module-types.hpp").read_text(encoding="utf-8")
    assert not [name for name in names if "/geo/" in name]


# Each module is generated alone, so the owner describes its external types also when only another module uses them.
@pytest.mark.parametrize(("representation", "spelled"), [("geo.GeoPointValue", "geo::GeoPointValue"), ("string", "std::string")])
def test_the_owner_writes_the_cpp_adapter_of_a_type_it_never_uses(tmp_path, representation, spelled):
    write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR.replace("geo.GeoPointValue", representation)})
    app = tmp_path / "app"
    app.mkdir()
    (app / "app.idl").write_text("import geo.GeoPoint;\nrecord Trip { start: GeoPoint; }\n", encoding="utf-8")
    (app / "module.yaml").write_text("module: {name: app}\nsources: [app.idl]\ndependencies: {geo: {path: ../geo/module.yaml}}\n", encoding="utf-8")
    Compiler.from_file(tmp_path / "geo/module.yaml").generate("cpp", tmp_path / "geo-out")
    names = Compiler.from_file(app / "module.yaml").generate("cpp", tmp_path / "app-out")

    assert f"Adapter<app::maps::GeoPoint, {spelled}, " in (tmp_path / "geo-out/bridge/common/geo/module-types.hpp").read_text(encoding="utf-8")
    assert "    app::maps::GeoPoint start;\n" in (tmp_path / "app-out/cpp/app/Trip.hpp").read_text(encoding="utf-8")
    assert "bridge/common/app/GeoPoint.hpp" not in names


def test_an_external_type_never_shares_its_bridge_file_with_a_declaration(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(IDL + '@cpp.name("GeoPoint")\nrecord Spot {\n    x: int32;\n}\n', encoding="utf-8")

    with pytest.raises(SemanticError, match="geo_spot and geo.GeoPoint give the same file geo/GeoPoint") as raised:
        Compiler.from_file(config).generate("cpp", tmp_path / "out")

    assert raised.value.code == "NATIVE_NAME"


# The bridge finds an adapter by the type of the app.
def test_two_external_types_never_share_a_cpp_type(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR, "types/spot.yaml": DESCRIPTOR.replace("name: GeoPoint", "name: Spot")})

    with pytest.raises(SemanticError, match="External types geo.GeoPoint and geo.Spot are the same C\\+\\+ type app::maps::GeoPoint") as raised:
        Compiler.from_file(config).generate("cpp", tmp_path / "out")

    assert raised.value.code == "NATIVE_NAME_COLLISION" and raised.value.span.source_name.endswith("types/spot.yaml")


TEXT_POINT = DESCRIPTOR.replace("geo.GeoPointValue", "string")
NUMBER_POINT = DESCRIPTOR.replace("geo.GeoPointValue", "float64")


@pytest.mark.parametrize(
    ("contents", "use", "line", "message"),
    [
        (NUMBER_POINT, "const Origin: GeoPoint = 1.0;\n", 14, "Module geo uses external type geo.GeoPoint as a constant. A constant has no caller that a failed cpp adapter could report to, so set targets.cpp.expose_representation in types/geo-point.yaml."),
        (TEXT_POINT, "record Names {\n    first: GeoPoint;\n    all: set<GeoPoint>;\n}\n", 16, "External type geo.GeoPoint is the key of a set or map, and PolyGlue cannot see how the app's type compares. Set targets.cpp.expose_representation in its descriptor"),
        (TEXT_POINT, "record Names {\n    counts: map<GeoPoint, int32>;\n}\n", 15, "External type geo.GeoPoint is the key of a set or map"),
        (NUMBER_POINT, "record Numbers {\n    all: list<GeoPoint>;\n    packed: array<GeoPoint>;\n}\n", 16, "External type geo.GeoPoint is an element of an array, which packs its numbers in one block, while a list converts each element."),
        (TEXT_POINT, "record Unique<T> {\n    all: set<T>;\n}\n\nrecord Names {\n    names: Unique<GeoPoint>;\n}\n", 19, "External type geo.GeoPoint is the key of a set or map"),
    ],
)
def test_a_position_no_adapter_converts_fails_at_the_idl_location_before_any_write(tmp_path, contents, use, line, message):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": contents})
    (tmp_path / "geo/geo.idl").write_text(IDL + use, encoding="utf-8")

    with pytest.raises(SemanticError, match=re.escape(message)) as raised:
        Compiler.from_file(config).generate("cpp", tmp_path / "out")

    assert raised.value.code == "NATIVE_UNSUPPORTED"
    assert raised.value.span.source_name.endswith("geo.idl") and raised.value.span.line == line
    assert not (tmp_path / "out").exists()


def test_a_weak_reference_to_a_resource_with_an_adapter_is_rejected(tmp_path):
    resource = descriptor(**{"name: GeoPoint": "name: TrackerHandle", "geo.GeoPointValue": "geo.Tracker", "semantics: value": "semantics: resource", "ownership: value": "ownership: owned"}).replace(CPP_TARGET, EXPOSED_CPP)
    config = write_module(tmp_path / "geo", {"types/tracker.yaml": resource})
    (tmp_path / "geo/geo.idl").write_text(IDL + "\ninterface Hikes {\n    watch(tracker: WeakRef<TrackerHandle>): void;\n}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="External type geo.TrackerHandle is the target of a weak reference, which owns no object an adapter could convert. Set targets.kotlin.expose_representation") as raised:
        Compiler.from_file(config).generate("kotlin", tmp_path / "out")

    assert raised.value.code == "NATIVE_UNSUPPORTED"


BOXES = "\nrecord Boxes {\n    host: Box<GeoPoint>;\n    plain: Box<GeoPointValue>;\n    lists: Box<list<GeoPoint>>;\n}\n"


def test_a_generic_record_of_an_external_type_is_an_instance_of_its_own(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(IDL + BOXES, encoding="utf-8")
    Compiler.from_file(config).generate("cpp", tmp_path / "cpp")
    header = read_api(tmp_path / "cpp", "geo", "cpp")

    assert "Box<app::maps::GeoPoint> host;" in header and "Box<GeoPointValue> plain;" in header and "Box<std::vector<app::maps::GeoPoint>> lists;" in header
    assert "geo.GeoPoint" in (tmp_path / "cpp/polyglue-manifest.json").read_text(encoding="utf-8")


def test_a_generic_record_of_an_external_type_has_its_name_on_managed_targets(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(IDL + BOXES, encoding="utf-8")
    Compiler.from_file(config).generate("kotlin", tmp_path / "kotlin")
    boxes = (tmp_path / "kotlin/kotlin/geo/Boxes.kt").read_text(encoding="utf-8")

    assert "val host: Box<GeoPoint>," in boxes and "val plain: Box<GeoPointValue>," in boxes and "val lists: Box<List<GeoPoint>>," in boxes and "import com.app.maps.GeoPoint\n" in boxes

    # Swift and C name the instance after the external type itself, not after its representation.
    swift = write_module(tmp_path / "swift", {"types/geo-point.yaml": DESCRIPTOR + SWIFT_TARGET}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  swift: {}\n")
    (tmp_path / "swift/geo.idl").write_text(IDL + BOXES, encoding="utf-8")
    Compiler.from_file(swift).generate("swift", tmp_path / "swift-out")
    assert "public struct BoxGeoPoint: Sendable {" in swift_text(tmp_path / "swift-out")


# An alias, a field of a generic record and a container around either name the instance of the external type, so each reads the declaration after the type was resolved.
@pytest.mark.parametrize("source", ["specialize Box<GeoPoint> as Pin;\ninterface Pins +cpp { pin(value: Pin): Pin; }\n", "specialize Box<GeoPoint> as Pin;\nrecord Pins { first: optional<Pin>; all: list<Pin>; }\n", "record Outer<T> { inner: Box<GeoPoint>; item: T; }\nrecord Pins { outer: Outer<int32>; }\n"])
def test_an_alias_and_a_generic_field_reach_the_instance_of_an_external_type(tmp_path, source):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(f"{IDL}\n{source}", encoding="utf-8")
    Compiler.from_file(config).generate("cpp", tmp_path / "cpp")

    assert "Box<app::maps::GeoPoint>" in read_api(tmp_path / "cpp", "geo", "cpp")

    Compiler.from_file(config).generate("kotlin", tmp_path / "kotlin")

    assert "Box<GeoPoint>" in "".join(path.read_text(encoding="utf-8") for path in (tmp_path / "kotlin/kotlin/geo").glob("*.kt"))


# Without a cpp adapter both instances are one C++ type, which the C API cannot convert to two structs.
def test_c_rejects_two_instances_that_are_one_cpp_type(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR.replace(CPP_TARGET, EXPOSED_CPP) + "  c: {expose_representation: true}\n"})
    (tmp_path / "geo/geo.idl").write_text(IDL + BOXES, encoding="utf-8")

    assert "cpp/geo/Boxes.hpp" in Compiler.from_file(config).generate("cpp", tmp_path / "cpp")

    with pytest.raises(SemanticError, match="geo.Box<geo.GeoPoint> and geo.Box<geo.GeoPointValue> are the same C\\+\\+ type") as raised:
        Compiler.from_file(config).generate("c", tmp_path / "out")

    assert raised.value.code == "NATIVE_NAME_COLLISION" and not (tmp_path / "out").exists()


# A module sees only the instances its own closure can include together.
def test_c_ignores_the_generic_instances_of_an_unrelated_module(tmp_path):
    write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR.replace(CPP_TARGET, EXPOSED_CPP) + "  c: {expose_representation: true}\n"}, targets="targets:\n  cpp: {}\n  kotlin: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL, encoding="utf-8")

    for name, use in (("host", "GeoPoint"), ("plain", "GeoPointValue")):
        (tmp_path / name).mkdir()
        (tmp_path / name / "main.idl").write_text(f"import geo.Box;\nimport geo.{use};\n\nrecord Held {{\n    box: Box<{use}>;\n}}\n", encoding="utf-8")
        (tmp_path / name / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [main.idl]\ndependencies:\n  geo: {{path: ../geo/module.yaml}}\ntargets:\n  cpp: {{}}\n  kotlin: {{}}\n", encoding="utf-8")

    project = tmp_path / "project.yaml"
    project.write_text("project: {name: app}\nmodules: [geo/module.yaml, host/module.yaml, plain/module.yaml]\n", encoding="utf-8")
    Compiler.from_file(project).generate("c", tmp_path / "out", module=("host",))

    assert "geo::Box<geo::GeoPointValue> box" in read_api(tmp_path / "out", "host", "cpp")


LABEL = DESCRIPTOR.replace("name: GeoPoint", "name: Label").replace("geo.GeoPointValue", "geo.LabelValue")
LABEL_USE = "\nrecord LabelValue {\n    text: string;\n}\n\nrecord Sign {\n    label: Label;\n}\n\ninterface Signs {\n    next(label: Label, suffix: string): Label;\n    all(signs: list<Sign>): list<Sign>;\n}\n"
CELSIUS = DESCRIPTOR.replace("name: GeoPoint", "name: Celsius").replace("geo.GeoPointValue", "float64")


def test_a_c_adapter_is_rejected_because_c_uses_the_representation(tmp_path):
    adapted_c = DESCRIPTOR + "  c:\n    type: app_geo_point\n    adapter: {type: app_geo_point, to_representation: to_value, from_representation: from_value}\n"
    config = write_module(tmp_path / "adapted", {"types/geo-point.yaml": adapted_c}, targets="targets:\n  c: {}\n  cpp: {}\n  kotlin: {}\n")
    (tmp_path / "adapted/geo.idl").write_text(IDL + ADAPTED_USE, encoding="utf-8")

    with pytest.raises(SemanticError, match="Module geo uses external type geo.GeoPoint. C uses the representation and generates no adapter, so set targets.c.expose_representation in types/geo-point.yaml.") as raised:
        Compiler.from_file(config).generate("c", tmp_path / "out")

    assert raised.value.code == "NATIVE_UNSUPPORTED"


JVM_USE = "\nrecord Visit {\n    point: GeoPoint;\n}\n\ninterface Trails {\n    trail(points: list<GeoPoint>): optional<GeoPoint>;\n    visit(visit: Visit): GeoPoint;\n}\n"


SWIFT_TARGET = "  swift:\n    type: Maps.GeoPoint\n    imports: [Maps]\n    adapter: {type: GeoPointAdapter, imports: [MapsAdapters], to_representation: toRepresentation, from_representation: fromRepresentation}\n"


def test_swift_converts_external_types_through_their_adapters(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + SWIFT_TARGET}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  swift: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE + "\nvariant Found {\n    Place: GeoPoint;\n    Nothing;\n}\n\nrecord Plain {\n    point: GeoPointValue;\n}\n\ninterface Finder {\n    find(): Found;\n    near(points: list<Visit>): Plain;\n}\n", encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("swift", output)
    source = swift_text(output)

    assert "import Maps\nimport MapsAdapters\n" in source
    assert "func trail(points: [Maps.GeoPoint]) throws -> Maps.GeoPoint?" in source
    assert "package enum GeoPointBridge: Bridge.External {\n    package typealias Value = Maps.GeoPoint\n    package typealias Representation = GeoPointValueBridge\n" in source
    assert "try GeoPointAdapter.toRepresentation(value)" in source and "try GeoPointAdapter.fromRepresentation(representation)" in source
    assert "try Visit(point: GeoPointBridge.read(value.point))" in source and "Bridge.List<VisitBridge>.read(points)" in source


# A representation that owns text crosses as the view of a call, and only the text opens a view that cannot fail.
def test_a_swift_adapter_converts_a_representation_that_owns_text(tmp_path):
    label = LABEL.replace(CPP_TARGET, EXPOSED_CPP) + SWIFT_TARGET.replace("Maps.GeoPoint", "Maps.Label").replace("GeoPointAdapter", "LabelAdapter")
    config = write_module(tmp_path / "geo", {"types/label.yaml": label}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  swift: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL + LABEL_USE + "\nrecord Labels {\n    label: Box<Label>;\n}\n", encoding="utf-8")

    Compiler.from_file(config).generate("swift", tmp_path / "out")
    source = swift_text(tmp_path / "out")

    assert "package typealias Representation = LabelValueBridge" in source
    assert "LabelBridge.write(value.label, memory)" in source
    assert "public struct BoxLabel: Sendable {\n    public var value: Maps.Label\n" in source


RESOURCE = {"name: GeoPoint": "name: TrackerHandle", "geo.GeoPointValue": "geo.Tracker", "semantics: value": "semantics: resource", "ownership: value": "ownership: owned"}
HIKES = "\nrecord Hike {\n    tracker: TrackerHandle;\n}\n\ninterface Hikes {\n    follow(tracker: TrackerHandle): TrackerHandle;\n    async later(tracker: TrackerHandle): TrackerHandle;\n    all(hike: Hike): list<TrackerHandle>;\n}\n"


def generate_resource(root: Path, target: str) -> Path:
    config = write_module(root / "geo", {"types/tracker.yaml": descriptor(**RESOURCE) + SWIFT_TARGET + OBJC_TARGET}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  swift: {}\n  objc: {}\n")
    (root / "geo/geo.idl").write_text(IDL + HIKES, encoding="utf-8")
    Compiler.from_file(config).generate(target, root / "out")
    return root / "out"


# Native code gives a result away and lends an argument, so the conversion that reads each one names its ownership.
def test_a_resource_reaches_swift_as_its_host_type(tmp_path):
    source = swift_text(generate_resource(tmp_path, "swift"))

    assert "func follow(tracker: Maps.GeoPoint) throws -> Maps.GeoPoint" in source
    assert "package func represent(" not in source and "Representation = TrackerBridge" in source
    assert "try object.follow(tracker: TrackerHandleBridge.read(tracker))" in source


OBJC_TARGET = "  objc:\n    type: APPGeoPoint\n    includes: [APPGeoPoint.h]\n    adapter: {type: APPGeoPointAdapter, includes: [APPGeoPointAdapter.h], to_representation: toRepresentation, from_representation: fromRepresentation}\n"


DART_TARGET = "  dart:\n    type: GeoPoint\n    imports: [package:maps/geo_point.dart]\n    adapter: {type: GeoPointAdapter, imports: [package:maps/geo_point_adapter.dart], to_representation: toRepresentation, from_representation: fromRepresentation}\n"


def write_dart_app(root: Path) -> None:
    (root / "maps/lib").mkdir(parents=True)
    (root / "maps/pubspec.yaml").write_text("name: maps\n", encoding="utf-8")
    (root / "maps/lib/geo_point_adapter.dart").write_text("final class GeoPointAdapter {}\n", encoding="utf-8")


def test_dart_converts_external_types_through_its_adapter_and_imports_only_where_values_convert(tmp_path):
    write_dart_app(tmp_path)
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + DART_TARGET}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  dart:\n    implementations: ../maps/lib/geo_point_adapter.dart\n")
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("dart", output)
    source = output / "dart/lib/src"
    trails = (source / "trails.dart").read_text(encoding="utf-8")
    codec = (source / "internal/geo_module.dart").read_text(encoding="utf-8")
    pubspec = (output / "dart/pubspec.yaml").read_text(encoding="utf-8")

    assert "import 'package:maps/geo_point.dart';" in trails and "geo_point_adapter" not in trails and "geo_point_value" not in trails
    assert "GeoPoint? trail(List<GeoPoint> points);" in trails
    assert "import 'package:maps/geo_point_adapter.dart';" in codec and "import '../geo_point_value.dart';" in codec
    assert "final class GeoPointCodec extends ExternalCodec<GeoPoint, GeoPointValue> {\n    const GeoPointCodec() : super(const GeoPointValueCodec(), GeoPointAdapter.toRepresentation, GeoPointAdapter.fromRepresentation);" in codec
    assert "ListCodec(GeoPointCodec())" in trails
    assert "  maps:\n    path: ../../maps\n" in pubspec


def test_a_dart_adapter_comes_from_the_app_package(tmp_path):
    write_dart_app(tmp_path)
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + DART_TARGET}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  dart: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")

    with pytest.raises(SemanticError, match="External type geo.GeoPoint imports package:maps/geo_point.dart, package:maps/geo_point_adapter.dart for its dart adapter") as raised:
        Compiler.from_file(config).generate("dart", tmp_path / "out")

    assert raised.value.code == "IMPLEMENTATION_LIBRARY"


WASM_TARGET = "  wasm:\n    type: GeoPoint\n    imports: [./geo-point.mjs]\n    adapter: {type: GeoPointAdapter, imports: [./geo-point-adapter.mjs], to_representation: toRepresentation, from_representation: fromRepresentation}\n"
WASM_BLOCK = "targets:\n  cpp: {}\n  kotlin: {}\n  wasm: {}\n"


def test_javascript_converts_external_types_and_its_declarations_name_the_host_type(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + WASM_TARGET}, targets=WASM_BLOCK)
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("wasm", output)
    script = (output / "js/geo.mjs").read_text(encoding="utf-8")
    types = (output / "js/geo.d.mts").read_text(encoding="utf-8")

    assert 'import { GeoPointAdapter } from "./geo-point-adapter.mjs";' in script and 'from "./geo-point.mjs"' not in script
    assert 'import type { GeoPoint } from "./geo-point.mjs";' in types and "GeoPointAdapter" not in types
    assert "trail(points: readonly GeoPoint[]): GeoPoint | null;" in types
    assert "const geoPointType = external(GeoPointValue, (value) => GeoPointAdapter.toRepresentation(value), (value) => GeoPointAdapter.fromRepresentation(value));" in script


DOTTED_HOST = ("type: GeoPoint\n", "type: maps.GeoPoint\n", "WASM_EXTERNAL_IMPORT", "must name maps.GeoPoint as an export of exactly one ES module")
TWO_MODULES = ("imports: [./geo-point.mjs]\n", "imports: [./geo-point.mjs, ./other.mjs]\n", "WASM_EXTERNAL_IMPORT", "must name GeoPoint as an export of exactly one ES module")
TAKEN_HOST = ("type: GeoPoint\n", "type: Visit\n", "WASM_NAME_COLLISION", "imports a JavaScript name that is already used: Visit")


@pytest.mark.parametrize(("old", "new", "code", "message"), [DOTTED_HOST, TWO_MODULES, TAKEN_HOST])
def test_a_javascript_mapping_names_one_free_export_of_one_module(tmp_path, old, new, code, message):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + WASM_TARGET.replace(old, new)}, targets=WASM_BLOCK)
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")

    with pytest.raises(SemanticError, match=message) as raised:
        Compiler.from_file(config).generate("wasm", tmp_path / "out")

    assert raised.value.code == code
    assert not (tmp_path / "out").exists()


PYTHON_TARGET = "  python:\n    type: GeoPoint\n    imports: [maps.geo_point]\n    adapter: {type: GeoPointAdapter, imports: [maps.geo_point_adapter], to_representation: to_representation, from_representation: from_representation}\n"
PYTHON_BLOCK = "targets:\n  cpp: {}\n  kotlin: {}\n  python: {}\n"


def test_python_converts_external_types_and_loads_the_adapter_with_the_first_conversion(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + PYTHON_TARGET}, targets=PYTHON_BLOCK)
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("python", output)
    trails, visit = ((output / "python/geo" / name).read_text(encoding="utf-8") for name in ("trails.py", "visit.py"))
    tag, bridge = ((output / "python/internal/geo" / name).read_text(encoding="utf-8") for name in ("module-types.hpp", "module-types.hpp"))

    # Only the class of the app appears in Python. The adapter loads with the first conversion, because its module may import the package.
    assert "from maps.geo_point import GeoPoint\n" in visit and "    point: GeoPoint\n" in visit
    assert "points: Sequence[GeoPoint]) -> GeoPoint | None" in trails and "adapter" not in trails + visit
    assert "struct GeoPoint : polyglue::python::External<" in tag and '"maps.geo_point_adapter", "GeoPointAdapter", "to_representation", "from_representation"> {};' in tag
    assert "namespace geo::python {\n\nstruct GeoPoint;\n" in bridge and "using Types = TypeList<geo::python::GeoPoint>;" in bridge


# The C++ instance holds the representation or the type of C++, so the bridge names the members that go through the adapter of Python.
def test_a_generic_record_over_an_external_type_converts_its_members_in_python(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + PYTHON_TARGET}, targets=PYTHON_BLOCK)
    (tmp_path / "geo/geo.idl").write_text(IDL + "record Crate<T> { item: T; count: int32; }\nrecord Rack { box: Crate<GeoPoint>; }\ninterface Crates +cpp { swap(box: Crate<GeoPoint>): Crate<int32>; }\n", encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("python", output)
    crates, rack = ((output / "python/internal/geo" / name).read_text(encoding="utf-8") for name in ("Crates.cpp", "module-types.hpp"))

    assert re.search(r"geo::Crate<std::int32_t>\(polyglue::python::Shape<geo::Crate<[^<>]+>, geo::python::GeoPoint, std::int32_t>\)", crates)
    assert "namespace geo::python {\n\nstruct GeoPoint;\n" in rack and "TypeList<polyglue::python::Shape<" in rack
    assert "def swap(self, box: Crate[GeoPoint]) -> Crate[int]: ..." in (output / "python/geo/crates.py").read_text(encoding="utf-8")


@pytest.mark.parametrize(("old", "new"), [("imports: [maps.geo_point]", "imports: [./geo_point]"), ("imports: [maps.geo_point]", "imports: [maps, geo]"), ("type: GeoPoint\n", "type: maps::GeoPoint\n"), ("imports: [maps.geo_point]", "imports: [maps.class]")])
def test_a_python_mapping_names_one_member_of_one_module(tmp_path, old, new):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + PYTHON_TARGET.replace(old, new)}, targets=PYTHON_BLOCK)
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")

    with pytest.raises(SemanticError, match="as a member of exactly one Python module") as raised:
        Compiler.from_file(config).generate("python", tmp_path / "out")

    assert raised.value.code == "PYTHON_EXTERNAL_IMPORT"
    assert not (tmp_path / "out").exists()


CSHARP_TARGET = "  csharp:\n    type: App.Maps.GeoPoint\n    adapter: {type: App.Maps.GeoPointAdapter, to_representation: ToRepresentation, from_representation: FromRepresentation}\n"
CSHARP_BLOCK = "targets:\n  cpp: {}\n  kotlin: {}\n  csharp: {}\n"


def test_csharp_converts_external_types_through_the_full_names_of_the_host_type_and_adapter(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + CSHARP_TARGET}, targets=CSHARP_BLOCK)
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("csharp", output)
    trails, visit, bridge = ((output / "csharp" / name).read_text(encoding="utf-8") for name in ("Trails.cs", "Visit.cs", "Internal/GeoModule.cs"))

    assert "global::App.Maps.GeoPoint? Trail(IReadOnlyList<global::App.Maps.GeoPoint> points);" in trails
    assert "public sealed record Visit(global::App.Maps.GeoPoint Point);" in visit
    assert "Conversion.Convert(global::App.Maps.GeoPointAdapter.FromRepresentation, reader.ReadGeoPointValue());" in bridge
    assert "writer.Write(Conversion.Convert(global::App.Maps.GeoPointAdapter.ToRepresentation, value));" in bridge


@pytest.mark.parametrize(("old", "new"), [("type: App.Maps.GeoPoint\n", "type: App::Maps::GeoPoint\n"), ("type: App.Maps.GeoPoint\n", "type: GeoPoint\n    imports: [App.Maps]\n")])
def test_a_csharp_mapping_gives_full_dotted_names(tmp_path, old, new):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + CSHARP_TARGET.replace(old, new)}, targets=CSHARP_BLOCK)
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")

    with pytest.raises(SemanticError, match="as full dotted C# names, without imports") as raised:
        Compiler.from_file(config).generate("csharp", tmp_path / "out")

    assert raised.value.code == "CSHARP_EXTERNAL_TYPE"
    assert not (tmp_path / "out").exists()


# A host type may be a class, whose nullable form the CLR does not tell apart, so overloads that differ only by it are one method.
def test_csharp_overloads_on_an_optional_host_type_collide(tmp_path):
    overloads = "\ninterface Trails {\n    trail(point: GeoPoint): void;\n    trail(point: optional<GeoPoint>): void;\n}\n"
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + CSHARP_TARGET}, targets=CSHARP_BLOCK)
    (tmp_path / "geo/geo.idl").write_text(IDL + overloads, encoding="utf-8")

    with pytest.raises(SemanticError, match="C# overloads of Trails.Trail have the same parameter types"):
        Compiler.from_file(config).generate("csharp", tmp_path / "out")


def test_an_interface_cannot_inherit_from_an_external_resource(tmp_path):
    resource = descriptor(**{"name: GeoPoint": "name: TrackerHandle", "geo.GeoPointValue": "geo.Tracker", "semantics: value": "semantics: resource", "ownership: value": "ownership: owned"})
    config = write_module(tmp_path / "geo", {"types/tracker.yaml": resource})
    (tmp_path / "geo/geo.idl").write_text(IDL + "\ninterface Fleet : TrackerHandle {\n    size(): int32;\n}\n", encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        analyze_source_config(config)

    assert raised.value.code == "INVALID_BASE_TYPE"


@pytest.mark.parametrize(("use", "code"), [("GeoPoint<int32>", "TYPE_ARITY"), ("array<GeoPoint>", "INVALID_ARRAY_ELEMENT"), ("Box<GeoPoint<int32>>", "TYPE_ARITY"), ("map", "TYPE_ARITY"), ("set", "TYPE_ARITY")])
def test_an_external_type_is_checked_like_its_representation(tmp_path, use, code):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": EXPOSED})
    (tmp_path / "geo/geo.idl").write_text(IDL + f"\nrecord Visit {{\n    point: {use};\n}}\n", encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        analyze_source_config(config)

    assert raised.value.code == code


def test_a_private_representation_is_rejected(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": EXPOSED})
    (tmp_path / "geo/geo.idl").write_text(IDL.replace("record GeoPointValue", "private record GeoPointValue"), encoding="utf-8")

    with pytest.raises(SemanticError, match="must be a scalar or a public record") as raised:
        analyze_source_config(config)

    assert raised.value.code == "EXTERNAL_TYPE_REPRESENTATION"


SCALAR_IDL = """enum ModeValue {
    Walk = 1,
}

record Leg {
    length: Celsius;
    detour: optional<Celsius>;
    open: Open;
    data: Data;
}

variant Found {
    Near: Celsius;
    Raw: Data;
}

interface Meter {
    add(length: Celsius, detour: optional<Celsius>): Celsius;
    check(open: Open, mode: Mode): Result<Leg, Mode>;
}
"""

SCALAR_HOSTS = {
    "java": "    type: app.{name}\n    adapter: {{type: app.{name}Adapter, to_representation: to, from_representation: from}}\n",
    "kotlin": "    type: app.{name}\n    adapter: {{type: app.{name}Adapter, to_representation: to, from_representation: from}}\n",
    "swift": "    type: App.{name}\n    imports: [App]\n    adapter: {{type: {name}Adapter, to_representation: to, from_representation: from}}\n",
    "dart": "    type: {name}\n    imports: [package:app/hosts.dart]\n    adapter: {{type: {name}Adapter, imports: [package:app/adapters.dart], to_representation: to, from_representation: from}}\n",
    "objc": "    type: APP{name}\n    includes: [App.h]\n    adapter: {{type: APP{name}Adapter, includes: [App.h], to_representation: to, from_representation: from}}\n",
}


def generate_scalars(root: Path, target: str, *, data: str, extra: str = "") -> Path:
    representations = {"Celsius": "float64", "Open": "bool", "Mode": "geo.ModeValue", "Data": data}
    mapping = "  cpp: {expose_representation: true}\n" + f"  {target}:\n"
    descriptors = {f"types/{name.lower()}.yaml": f'schema_version: 1\nname: {name}\nversion: "1.0.0"\nrepresentation: {representation}\nsemantics: value\nownership: value\ntargets:\n{mapping}{SCALAR_HOSTS[target].format(name=name)}' for name, representation in representations.items()}
    settings = "{implementations: ../app/lib/adapters.dart}" if target == "dart" else "{}"

    if target == "dart":
        (root / "app/lib").mkdir(parents=True)
        (root / "app/pubspec.yaml").write_text("name: app\n", encoding="utf-8")
        (root / "app/lib/adapters.dart").write_text("", encoding="utf-8")

    config = write_module(root / "geo", descriptors, targets=f"targets:\n  cpp: {{}}\n  {target}: {settings}\n")
    (root / "geo/geo.idl").write_text(SCALAR_IDL + extra, encoding="utf-8")

    Compiler.from_file(config).generate(target, root / "out")
    return root / "out"


# A file that uses an external type names only the app's type, and the one that converts it names its adapter as well.
def test_dart_files_import_only_the_types_they_name_of_a_host_type(tmp_path):
    output = generate_scalars(tmp_path, "dart", data="date", extra="interface Diary { next(day: Data, last: optional<Data>): Stream<Data>; }\n") / "dart/lib/src"
    diary = (output / "diary.dart").read_text(encoding="utf-8")
    codec = (output / "internal/geo_module.dart").read_text(encoding="utf-8")

    assert "import 'package:app/hosts.dart';" in diary and "package:app/adapters.dart" not in diary and "DateTime" not in diary
    assert "import 'package:app/adapters.dart';" in codec and "super(Codecs.date, DataAdapter.to, DataAdapter.from);" in codec
    assert "final Celsius length;" in (output / "leg.dart").read_text(encoding="utf-8")


def test_swift_shows_a_host_type_over_a_scalar(tmp_path):
    source = swift_text(generate_scalars(tmp_path, "swift", data="int32"))

    assert "func add(length: App.Celsius, detour: App.Celsius?) throws -> App.Celsius" in source
    assert "Bridge.Optional<CelsiusBridge>.read(detour)" in source and "Representation = Bridge.Number<Double>" in source
    assert "PolyGlueResult<Leg, App.Mode>" in source


SPAN = "record Span {\n    start: int32;\n    point: GeoPoint;\n}\n"
ROADS = """import geo.Span;

record Road {
    lanes: int32;
    span: Span;
}

interface Planner {
    widen(road: Road): Road;
    async later(road: Road): Road;
}
"""


# The importing module names only a record of the other module, and the external type stands inside that record.
def write_importer(root: Path, descriptor_text: str, target: str) -> Path:
    write_module(root / "geo", {"types/geo-point.yaml": descriptor_text}, targets=f"targets:\n  {target}: {{}}\n")
    (root / "geo/geo.idl").write_text(IDL + "\n" + SPAN, encoding="utf-8")
    roads = root / "roads"
    roads.mkdir()
    (roads / "roads.idl").write_text(ROADS, encoding="utf-8")
    config = roads / "module.yaml"
    config.write_text(f"module: {{name: roads}}\nsources: [roads.idl]\ndependencies:\n  geo: {{path: ../geo/module.yaml}}\ntargets:\n  {target}: {{}}\n", encoding="utf-8")
    return config


# Swift adapters are internal to the module that owns the external type, so an importing module calls the package functions of the owner.
def test_a_swift_module_leaves_an_imported_external_type_to_the_module_that_owns_it(tmp_path):
    config = write_importer(tmp_path, DESCRIPTOR + SWIFT_TARGET, "swift")
    (tmp_path / "roads/roads.idl").write_text("import geo.GeoPoint;\n\nrecord Stop {\n    point: GeoPoint;\n}\n\ninterface Planner +cpp {\n    next(stop: Stop): GeoPoint;\n}\n", encoding="utf-8")

    Compiler.from_file(tmp_path / "geo/module.yaml").generate("swift", tmp_path / "owner")
    Compiler.from_file(config).generate("swift", tmp_path / "importer")
    owner = swift_text(tmp_path / "owner")
    importer = swift_text(tmp_path / "importer")

    assert "try GeoPointAdapter.toRepresentation(value)" in owner and "import MapsAdapters" in owner
    assert "GeoPointAdapter" not in importer and "import MapsAdapters" not in importer
    assert "import Maps\n" in importer and "import Geo\n" in importer and "GeoPointBridge.read(value.point)" in importer


# The module that owns an external type describes its adapter, and a module that imports it includes that description.
def test_a_python_module_leaves_an_imported_external_type_to_the_module_that_owns_it(tmp_path):
    config = write_importer(tmp_path, DESCRIPTOR + PYTHON_TARGET, "python")
    (tmp_path / "roads/roads.idl").write_text("import geo.GeoPoint;\nrecord Stop { point: GeoPoint; }\ninterface Planner +cpp { next(stop: Stop): GeoPoint; }\ninterface Limits { const MAX: int32 = 3; }\n", encoding="utf-8")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    files = {path.relative_to(tmp_path / "out/python").as_posix(): path.read_text(encoding="utf-8") for path in (tmp_path / "out/python").rglob("*.*")}

    assert "internal/roads/GeoPoint.hpp" not in files and "internal/roads/Limits.cpp" not in files
    assert "#include <python/internal/geo/module-types.hpp>\n" in files["internal/roads/Planner.cpp"] and "void" not in files["roads/planner.py"]
    assert "from maps.geo_point import GeoPoint\n" in files["roads/stop.py"]


def test_a_record_that_holds_an_optional_host_type_derives_no_equality(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(IDL + "\nrecord Visit {\n    point: optional<GeoPoint>;\n}\n\nrecord Tree {\n    point: GeoPoint;\n    children: list<Tree>;\n}\n", encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    header = read_api(output, "geo", "cpp")

    for name in ("Visit", "Tree"):
        body = header[header.index(f"struct {name} {{") : header.index("};", header.index(f"struct {name} {{"))]
        assert "operator==" not in body


# Objective-C passes the class of the app, also where two types of the IDL have one C++ type, and an importing module uses the adapter of the module that declares the type.
def test_objc_converts_external_types_through_the_adapter_of_their_module(tmp_path):
    config = write_importer(tmp_path, DESCRIPTOR + OBJC_TARGET, "objc")
    (tmp_path / "roads/roads.idl").write_text("import geo.GeoPoint;\ninterface Planner { go(point: GeoPoint): GeoPoint; }\n", encoding="utf-8")
    geo = objc_files(tmp_path / "geo/module.yaml", tmp_path / "owner")
    roads = objc_files(config, tmp_path / "importer")
    adapter = geo["internal/geo-module-types.hpp"]

    assert "struct GeoPoint : polyglue::objc::Adapted<app::maps::GeoPoint, APPGeoPoint, geo::GeoPointValue> {" in adapter
    assert "static id toRepresentation(APPGeoPoint *value, NSError **error) { return [APPGeoPointAdapter toRepresentation:value error:error]; }" in adapter and "#include <APPGeoPointAdapter.h>" in adapter
    assert "internal/geo-module-types.hpp" not in roads and any("#include <objc/internal/geo-module-types.hpp>" in text and "geo::objc::GeoPoint" in text for text in roads.values())
    assert "@class APPGeoPoint;" in roads["roads-planner.h"] and "- (nullable APPGeoPoint *)go:(APPGeoPoint *)point error:" in roads["roads-planner.h"]


# The app's own type decides itself whether it can be copied, and one over a number is an object.
def test_objc_holds_the_class_of_the_app_as_it_is(tmp_path):
    output = generate_scalars(tmp_path, "objc", data="bytes")
    text = objc_text(output)

    assert "@property (nonatomic, readonly) APP" in text and "copy) APP" not in text and "NSNumber *> *)" not in text.partition("APPData")[0]


# Without an adapter for Objective-C, its API has the representation, and the bridge still converts it to the type of the C++ app.
def test_objc_without_an_adapter_uses_the_representation(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + "  objc: {expose_representation: true}\n"}, targets="targets:\n  cpp: {}\n  objc: {}\n")
    (tmp_path / "geo/geo.idl").write_text(f"{IDL}\ninterface Trail +cpp {{ last(): GeoPoint; }}\n", encoding="utf-8")
    files = objc_files(config, tmp_path / "out")

    assert not any("adapter" in name for name in files) and any("GeoGeoPointValue *" in text for name, text in files.items() if name.endswith(".h"))
    assert any("#include <bridge/common/geo/module-types.hpp>" in text for name, text in files.items() if name.startswith("internal/"))
