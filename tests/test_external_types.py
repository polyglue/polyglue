import json
import re
from pathlib import Path

import pytest
from native_headers import read_header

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
    manifest = json.loads((output / "polyglue-manifest.json").read_text(encoding="utf-8"))
    entry = manifest["external_types"]["GeoPoint"]

    assert entry["version"] == "1.0.0" and entry["representation"] == "geo.GeoPointValue" and entry["semantics"] == "value" and entry["ownership"] == "value"
    assert entry["descriptor"] == "types/geo-point.yaml" and len(entry["sha256"]) == 64

    (tmp_path / "geo/types/geo-point.yaml").write_text(DESCRIPTOR.replace('"1.0.0"', '"1.1.0"'), encoding="utf-8")
    Compiler.from_file(config).generate("cpp", output, overwrite_owned=True)
    regenerated = json.loads((output / "polyglue-manifest.json").read_text(encoding="utf-8"))

    assert regenerated["external_types"]["GeoPoint"]["version"] == "1.1.0"
    assert regenerated["input_fingerprint"] != manifest["input_fingerprint"]


def test_a_module_without_descriptors_records_no_external_types(tmp_path):
    config = write_module(tmp_path / "geo", {})
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)

    assert json.loads((output / "polyglue-manifest.json").read_text(encoding="utf-8"))["external_types"] == {}


def test_a_resource_maps_to_an_interface_and_a_scalar_backed_value_exposes_its_representation(tmp_path):
    resource = descriptor(**{"name: GeoPoint": "name: TrackerHandle", "geo.GeoPointValue": "geo.Tracker", "semantics: value": "semantics: resource", "ownership: value": "ownership: owned"})
    scalar = 'schema_version: 1\nname: Celsius\nversion: "2.0.0"\nrepresentation: float64\nsemantics: value\nownership: value\ntargets:\n  cpp: {expose_representation: true}\n  kotlin: {expose_representation: true}\n'
    config = write_module(tmp_path / "geo", {"types/tracker.yaml": resource, "types/celsius.yaml": scalar})
    output = tmp_path / "out"

    Compiler.from_file(config).generate("kotlin", output)
    recorded = json.loads((output / "polyglue-manifest.json").read_text(encoding="utf-8"))["external_types"]

    assert {name: (entry["representation"], entry["ownership"]) for name, entry in recorded.items()} == {"Celsius": ("float64", "value"), "TrackerHandle": ("geo.Tracker", "owned")}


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
    header = read_header(output / "geo.hpp")

    assert "virtual GeoPointValue current() = 0;" in header
    assert "::std::vector<GeoPointValue> history()" in header
    assert "find(::std::optional<GeoPointValue> point)" in header
    assert "GeoPointValue point;" in header and "Box<::geo::GeoPointValue> box;" in header


def test_another_module_imports_an_external_type_with_an_alias_and_names_it_qualified(tmp_path):
    write_module(tmp_path / "geo", {"types/geo-point.yaml": EXPOSED}, targets="targets:\n  cpp: {include_prefix: geo}\n  kotlin: {}\n")
    app = tmp_path / "app"
    app.mkdir()
    (app / "app.idl").write_text("import geo.GeoPoint as Place;\n\nrecord GeoPoint {\n    label: string;\n}\n\nrecord Trip {\n    start: Place;\n    end: geo.GeoPoint;\n    note: GeoPoint;\n}\n", encoding="utf-8")
    config = app / "module.yaml"
    config.write_text("module: {name: app}\nsources: [app.idl]\ndependencies:\n  geo: {path: ../geo/module.yaml}\ntargets:\n  cpp: {}\n", encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    header = read_header(output / "app.hpp")

    assert "::geo::GeoPointValue start;" in header and "::geo::GeoPointValue end;" in header and "GeoPoint note;" in header


ADAPTED_USE = """
interface Locations +cpp {
    static create(): Locations;
    current(): GeoPoint;
    move(point: GeoPoint, meters: float64): GeoPoint;
    async last(): GeoPoint;
}
"""


def test_a_cpp_adapter_converts_direct_arguments_and_results(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(IDL + ADAPTED_USE, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    header = read_header(output / "geo.hpp")

    assert "virtual ::app::maps::GeoPoint move(::app::maps::GeoPoint point, double meters) = 0;" in header
    assert "virtual ::polyglue::Future<::app::maps::GeoPoint> last() = 0;" in header
    assert "::polyglue::detail::ExternalConversion::run([&] { return ::app::maps::GeoPointAdapter::fromRepresentation(::geo::detail::Conversion<geo_geo_point_value>::fromNative(arg1)); })" in header
    assert "::polyglue::detail::ExternalConversion::run([&] { return ::app::maps::GeoPointAdapter::toRepresentation(value); })" in header
    assert "#include <app/maps/geo-point.hpp>" in header
    assert header.index("struct GeoPointValue {") < header.index("#include <geo-point-adapter.hpp>") < header.index("class Locations {")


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
    Compiler.from_file(config).generate("kotlin", tmp_path / "kotlin")
    header = read_header(tmp_path / "cpp/geo.hpp")
    boxes = (tmp_path / "kotlin/kotlin/geo/Boxes.kt").read_text(encoding="utf-8")

    assert "struct Box<::app::maps::GeoPoint> {" in header and "struct Box<::geo::GeoPointValue> {" in header and "struct Box<::std::vector<::app::maps::GeoPoint>> {" in header
    assert "val `host`: BoxGeoPoint," in boxes and "val `plain`: BoxGeoPointValue," in boxes and "val `lists`: BoxListGeoPoint," in boxes
    assert "val `value`: com.app.maps.GeoPoint" in (tmp_path / "kotlin/kotlin/geo/BoxGeoPoint.kt").read_text(encoding="utf-8")

    # Swift, Kotlin and C name the instance after the external type itself, not after its representation.
    swift = write_module(tmp_path / "swift", {"types/geo-point.yaml": DESCRIPTOR + SWIFT_TARGET}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  swift: {}\n")
    (tmp_path / "swift/geo.idl").write_text(IDL + BOXES, encoding="utf-8")
    Compiler.from_file(swift).generate("swift", tmp_path / "swift-out")
    assert "public struct BoxGeoPoint: Swift.Sendable {" in (tmp_path / "swift-out/geo.swift").read_text(encoding="utf-8")

    manifest = json.loads((tmp_path / "cpp/polyglue-manifest.json").read_text(encoding="utf-8"))
    assert "geo.GeoPoint" in json.dumps(manifest)


# An alias, a field of a generic record and a container around either name the instance of the external type, so each reads the declaration after the type was resolved.
@pytest.mark.parametrize("source", ["specialize Box<GeoPoint> as Pin;\ninterface Pins +cpp { pin(value: Pin): Pin; }\n", "specialize Box<GeoPoint> as Pin;\nrecord Pins { first: optional<Pin>; all: list<Pin>; }\n", "record Outer<T> { inner: Box<GeoPoint>; item: T; }\nrecord Pins { outer: Outer<int32>; }\n"])
def test_an_alias_and_a_generic_field_reach_the_instance_of_an_external_type(tmp_path, source):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(f"{IDL}\n{source}", encoding="utf-8")
    Compiler.from_file(config).generate("cpp", tmp_path / "cpp")
    Compiler.from_file(config).generate("kotlin", tmp_path / "kotlin")

    assert "struct Box<::app::maps::GeoPoint> {" in read_header(tmp_path / "cpp/geo.hpp")
    assert "val `value`: com.app.maps.GeoPoint" in (tmp_path / "kotlin/kotlin/geo/BoxGeoPoint.kt").read_text(encoding="utf-8")


# Without a cpp adapter both instances are the template instance of the representation, which C++ cannot specialize twice.
def test_cpp_rejects_two_instances_that_are_one_template_instance(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR.replace(CPP_TARGET, EXPOSED_CPP)})
    (tmp_path / "geo/geo.idl").write_text(IDL + BOXES, encoding="utf-8")
    Compiler.from_file(config).generate("kotlin", tmp_path / "kotlin")

    with pytest.raises(SemanticError, match="geo.Box<geo.GeoPoint> and geo.Box<geo.GeoPointValue> are the same C\\+\\+ type") as raised:
        Compiler.from_file(config).generate("cpp", tmp_path / "out")

    assert raised.value.code == "NATIVE_NAME_COLLISION" and not (tmp_path / "out").exists()


# A module sees only the instances its own closure can include together.
def test_cpp_ignores_the_generic_instances_of_an_unrelated_module(tmp_path):
    write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR.replace(CPP_TARGET, EXPOSED_CPP)}, targets="targets:\n  cpp: {include_prefix: geo}\n  kotlin: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL, encoding="utf-8")

    for name, use in (("host", "GeoPoint"), ("plain", "GeoPointValue")):
        (tmp_path / name).mkdir()
        (tmp_path / name / "main.idl").write_text(f"import geo.Box;\nimport geo.{use};\n\nrecord Held {{\n    box: Box<{use}>;\n}}\n", encoding="utf-8")
        (tmp_path / name / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [main.idl]\ndependencies:\n  geo: {{path: ../geo/module.yaml}}\ntargets:\n  cpp: {{include_prefix: {name}}}\n  kotlin: {{}}\n", encoding="utf-8")

    project = tmp_path / "project.yaml"
    project.write_text("project: {name: app}\nmodules: [geo/module.yaml, host/module.yaml, plain/module.yaml]\n", encoding="utf-8")
    Compiler.from_file(project).generate("cpp", tmp_path / "out", module=("host",))

    assert "Box<::geo::GeoPointValue> box" in read_header(tmp_path / "out/include/host/host.hpp")


def test_a_cpp_adapter_converts_record_fields_and_variant_cases_without_derived_equality(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(IDL + "\nrecord Visit {\n    name: string;\n    point: GeoPoint;\n}\n\nvariant Found {\n    Place: GeoPoint;\n    Nothing;\n}\n\nrecord Plain {\n    point: GeoPointValue;\n}\n", encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    header = read_header(output / "geo.hpp")
    visit = header[header.index("struct Visit {") : header.index("};", header.index("struct Visit {"))]
    plain = header[header.index("struct Plain {") : header.index("};", header.index("struct Plain {"))]

    assert "::app::maps::GeoPoint point;" in visit and "operator==" not in visit and "operator==" in plain
    assert "static ::geo::Found fromNative(const geo_found& value) {" in header
    assert "static ::geo::Plain fromNative(const geo_plain& value) noexcept {" in header and "static ::geo::Visit fromNative(const geo_visit& value) {" in header


def test_a_cpp_adapter_converts_optionals_lists_results_and_map_values(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    containers = "\ninterface Trails +cpp {\n    static create(): Trails;\n    maybe(point: optional<GeoPoint>): list<GeoPoint>;\n    check(points: map<string, GeoPoint>): Result<GeoPoint, string>;\n    plain(points: list<GeoPointValue>): void;\n}\n"
    (tmp_path / "geo/geo.idl").write_text(IDL + containers, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    header = read_header(output / "geo.hpp")

    assert "virtual ::std::vector<::app::maps::GeoPoint> maybe(::std::optional<::app::maps::GeoPoint> point) = 0;" in header
    assert "virtual ::polyglue::Result<::app::maps::GeoPoint, ::std::string> check(::std::map<::std::string, ::app::maps::GeoPoint> points) = 0;" in header
    assert "virtual void plain(::std::vector<GeoPointValue> points) = 0;" in header
    assert "struct Conversion<geo_list_external_geo_geo_point>" in header and "struct Conversion<geo_list_geo_point_value>" in header


LABEL = DESCRIPTOR.replace("name: GeoPoint", "name: Label").replace("geo.GeoPointValue", "geo.LabelValue")
LABEL_USE = "\nrecord LabelValue {\n    text: string;\n}\n\nrecord Sign {\n    label: Label;\n}\n\ninterface Signs {\n    next(label: Label, suffix: string): Label;\n    all(signs: list<Sign>): list<Sign>;\n}\n"
CELSIUS = DESCRIPTOR.replace("name: GeoPoint", "name: Celsius").replace("geo.GeoPointValue", "float64")


# The C value borrows the text of the representation an adapter makes, so every conversion keeps the representation in the storage of its call.
def test_a_cpp_adapter_keeps_a_representation_that_owns_storage_for_the_call(tmp_path):
    config = write_module(tmp_path / "geo", {"types/label.yaml": LABEL})
    use = "\ncallback Rename(label: Label): Label;\n\ninterface Labels {\n    all(labels: map<string, Label>): optional<Label>;\n    async next(sign: Sign): Label;\n    watch(rename: Rename): Stream<Label>;\n}\n"
    (tmp_path / "geo/geo.idl").write_text(IDL + LABEL_USE + use, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    header = read_header(output / "geo.hpp")
    kept = "listValues.keep(::polyglue::detail::ExternalConversion::run([&] { return ::app::maps::GeoPointAdapter::toRepresentation("

    assert header.count("::app::maps::GeoPointAdapter::toRepresentation(") == header.count(kept) > 0
    assert "static geo_sign toNative(const ::geo::Sign& value, ::polyglue::detail::ListValue& listValues)" in header
    assert "static geo_optional_external_geo_label toNative(const ::std::optional<::app::maps::GeoPoint>& value, ::polyglue::detail::ListValue& listValues)" in header
    assert "using Rename = ::std::function<::app::maps::GeoPoint(::app::maps::GeoPoint)>;" in header


# A stream of an external type and a stream of its representation convert differently, so each has its own codec.
def test_a_cpp_adapter_converts_stream_elements_with_a_codec_of_their_own(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(IDL + "\ninterface Route {\n    points(): Stream<GeoPoint>;\n    values(): Stream<GeoPointValue>;\n}\n", encoding="utf-8")

    Compiler.from_file(config).generate("cpp", tmp_path / "out")
    header = read_header(tmp_path / "out/geo.hpp")

    assert "virtual ::polyglue::StreamSource<::app::maps::GeoPoint, ::geo::detail::StreamGeoGeoPointCodec> points() = 0;" in header
    assert "struct StreamGeoGeoPointCodec {" in header and "struct StreamGeoGeoPointValueCodec {" in header


def test_a_cpp_adapter_converts_each_element_of_a_list_of_numbers(tmp_path):
    config = write_module(tmp_path / "geo", {"types/celsius.yaml": CELSIUS})
    (tmp_path / "geo/geo.idl").write_text(IDL + "\ninterface Gauges +cpp {\n    static create(): Gauges;\n    read(): list<Celsius>;\n    plain(): list<float64>;\n}\n\ncallback Read(values: list<Celsius>): void;\n", encoding="utf-8")
    Compiler.from_file(config).generate("cpp", tmp_path / "out")
    header = read_header(tmp_path / "out/geo.hpp")

    assert "typedef struct geo_list_external_geo_celsius {\n    const double *items;" in read_header(tmp_path / "out/geo.h")
    assert "virtual ::std::vector<::app::maps::GeoPoint> read() = 0;" in header and "virtual ::std::vector<double> plain() = 0;" in header


def test_a_kotlin_adapter_converts_callbacks_streams_and_lists_of_numbers(tmp_path):
    exposed_cpp = {name: contents.replace(CPP_TARGET, EXPOSED_CPP) for name, contents in {"types/geo-point.yaml": DESCRIPTOR, "types/celsius.yaml": CELSIUS}.items()}
    config = write_module(tmp_path / "geo", exposed_cpp)
    (tmp_path / "geo/geo.idl").write_text(IDL + "\ncallback Located(point: GeoPoint): GeoPoint;\n\ninterface Route {\n    watch(located: Located): void;\n    points(): Stream<GeoPoint>;\n    heat(): list<Celsius>;\n}\n", encoding="utf-8")
    Compiler.from_file(config).generate("kotlin", tmp_path / "out")
    route = (tmp_path / "out/kotlin/geo/Route.kt").read_text(encoding="utf-8").replace("`", "")
    located = (tmp_path / "out/kotlin/geo/Located.kt").read_text(encoding="utf-8")

    assert "fun points(): kotlinx.coroutines.flow.Flow<com.app.maps.GeoPoint>" in route and "fun heat(): kotlin.collections.List<com.app.maps.GeoPoint>" in route
    assert "(`point`: com.app.maps.GeoPoint) -> com.app.maps.GeoPoint" in located


def test_a_c_adapter_is_rejected_because_c_uses_the_representation(tmp_path):
    adapted_c = DESCRIPTOR + "  c:\n    type: app_geo_point\n    adapter: {type: app_geo_point, to_representation: to_value, from_representation: from_value}\n"
    config = write_module(tmp_path / "adapted", {"types/geo-point.yaml": adapted_c}, targets="targets:\n  c: {}\n  cpp: {}\n  kotlin: {}\n")
    (tmp_path / "adapted/geo.idl").write_text(IDL + ADAPTED_USE, encoding="utf-8")

    with pytest.raises(SemanticError, match="Module geo uses external type geo.GeoPoint. C uses the representation and generates no adapter, so set targets.c.expose_representation in types/geo-point.yaml.") as raised:
        Compiler.from_file(config).generate("c", tmp_path / "out")

    assert raised.value.code == "NATIVE_UNSUPPORTED"


JVM_USE = "\nrecord Visit {\n    point: GeoPoint;\n}\n\ninterface Trails {\n    trail(points: list<GeoPoint>): optional<GeoPoint>;\n    visit(visit: Visit): GeoPoint;\n}\n"


def test_kotlin_converts_external_types_through_its_adapter_in_operations_fields_and_containers(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("kotlin", output)
    package = output / "kotlin/geo"
    trails = (package / "Trails.kt").read_text(encoding="utf-8")
    visit = (package / "Visit.kt").read_text(encoding="utf-8")
    optionals = (package / "polyglue-optionals.kt").read_text(encoding="utf-8")

    assert "fun `trail`(`points`: kotlin.collections.List<com.app.maps.GeoPoint>): com.app.maps.GeoPoint?" in trails
    assert "val `point`: com.app.maps.GeoPoint," in visit
    assert "polyglue.support.ExternalConversion.run { com.app.maps.GeoPointAdapter.fromRepresentation(polyglueReadGeoPointValue(words, offset + 0)) }" in visit
    assert "polyglueWriteGeoPointValue(polyglue.support.ExternalConversion.run { com.app.maps.GeoPointAdapter.toRepresentation(value) }, words, offset + 1)" in optionals
    assert (output / "support/jvm/polyglue/support/ExternalConversion.java").is_file()


def test_java_converts_external_types_through_its_adapter_in_operations_fields_and_containers(tmp_path):
    java = DESCRIPTOR + KOTLIN_TARGET.replace("kotlin:", "java:")
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": java}, targets="targets:\n  cpp: {}\n  java: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("java", output)
    package = output / "java/geo"
    trails = (package / "Trails.java").read_text(encoding="utf-8")
    codecs = (package / "PolyGlueCodecs.java").read_text(encoding="utf-8")

    assert "com.app.maps.GeoPoint trail(java.util.List<com.app.maps.GeoPoint> points);" in trails
    assert "polyglue.support.ExternalConversion.run(() -> com.app.maps.GeoPointAdapter.fromRepresentation(PolyGlueCodecs.readGeoPointValue(words, offset + 0)))" in codecs
    assert "PolyGlueCodecs.writeGeoPointValue(polyglue.support.ExternalConversion.run(() -> com.app.maps.GeoPointAdapter.toRepresentation(value.point())), words, offset + 0);" in codecs


SWIFT_TARGET = "  swift:\n    type: Maps.GeoPoint\n    imports: [Maps]\n    adapter: {type: GeoPointAdapter, imports: [MapsAdapters], to_representation: toRepresentation, from_representation: fromRepresentation}\n"


def test_swift_converts_external_types_through_throwing_helpers_in_operations_fields_and_containers(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + SWIFT_TARGET}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  swift: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE + "\nvariant Found {\n    Place: GeoPoint;\n    Nothing;\n}\n\nrecord Plain {\n    point: GeoPointValue;\n}\n\ninterface Finder {\n    find(): Found;\n    near(points: list<Visit>): Plain;\n}\n", encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("swift", output)
    source = (output / "geo.swift").read_text(encoding="utf-8")

    assert "import Maps\nimport MapsAdapters\n" in source
    assert "func trail(points: Swift.Array<Maps.GeoPoint>) throws -> Maps.GeoPoint?" in source
    assert "package func polyglueToNativeExternal_geo_GeoPoint(_ value: Maps.GeoPoint) throws -> geo_geo_point_value {" in source
    assert "try PolyGlueSupport.ExternalConversion.run { try GeoPointAdapter.fromRepresentation(representation) }" in source
    assert "package func polyglueToNative(_ value: Visit) throws -> geo_visit {" in source and "package func polyglueToNative(_ value: Found) throws -> geo_found {" in source
    assert "package func polyglueToNative(_ value: Plain) -> geo_plain {" in source and "package func polyglueFromNative(_ value: geo_visit) throws -> Visit {" in source
    assert "geo_visit(point: try polyglueToNativeExternal_geo_GeoPoint(value.point))" in source and "value.map { (item: Visit) throws -> geo_visit in try polyglueToNative(item) }" in source


# A representation that owns text crosses as the view of a call, and only the text opens a view that cannot fail.
def test_a_swift_adapter_converts_a_representation_that_owns_text(tmp_path):
    label = LABEL.replace(CPP_TARGET, EXPOSED_CPP) + SWIFT_TARGET.replace("Maps.GeoPoint", "Maps.Label").replace("GeoPointAdapter", "LabelAdapter")
    config = write_module(tmp_path / "geo", {"types/label.yaml": label}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  swift: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL + LABEL_USE, encoding="utf-8")

    Compiler.from_file(config).generate("swift", tmp_path / "out")
    source = (tmp_path / "out/geo.swift").read_text(encoding="utf-8")

    assert "package func polyglueRepresentation_geo_Label(_ value: Maps.Label) throws -> LabelValue {" in source and "polyglueToNativeExternal_geo_Label" not in source
    assert "package func polyglueFromNativeExternal_geo_Label(_ value: geo_label_value_owned) throws -> Maps.Label {" in source
    assert "let status = try polyglueWithNative(polyglueRepresentation_geo_Label(polyglueArg1)) { polyglueView1 in\n            PolyGlueSupport.Values.withView(polyglueArg2) { polyglueView2 in" in source
    assert "try polyglueToNative((try polyglueRepresentation_geo_Label(value.label)), in: arena)" in source


RESOURCE = {"name: GeoPoint": "name: TrackerHandle", "geo.GeoPointValue": "geo.Tracker", "semantics: value": "semantics: resource", "ownership: value": "ownership: owned"}
HIKES = "\nrecord Hike {\n    tracker: TrackerHandle;\n}\n\ninterface Hikes {\n    follow(tracker: TrackerHandle): TrackerHandle;\n    async later(tracker: TrackerHandle): TrackerHandle;\n    all(hike: Hike): list<TrackerHandle>;\n}\n"


def generate_resource(root: Path, target: str) -> Path:
    config = write_module(root / "geo", {"types/tracker.yaml": descriptor(**RESOURCE) + SWIFT_TARGET + OBJC_TARGET}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  swift: {}\n  objc: {}\n")
    (root / "geo/geo.idl").write_text(IDL + HIKES, encoding="utf-8")
    Compiler.from_file(config).generate(target, root / "out")
    return root / "out"


# Native code gives a result away and lends an argument, so the conversion that reads each one names its ownership.
def test_a_resource_reaches_swift_as_its_host_type(tmp_path):
    source = (generate_resource(tmp_path, "swift") / "geo.swift").read_text(encoding="utf-8")

    assert "func follow(tracker: Maps.GeoPoint) throws -> Maps.GeoPoint" in source
    assert "let polyglueLent1 = try polyglueLend(polyglueRepresentation_geo_TrackerHandle(polyglueArg1))" in source
    assert "package func polyglueFromNativeExternal_geo_TrackerHandle(taking value: polyglue_token) throws -> Maps.GeoPoint {" in source
    assert "package func polyglueFromNativeExternal_geo_TrackerHandle(retaining value: polyglue_token) throws -> Maps.GeoPoint {" in source
    assert "return try polyglueFromNativeExternal_geo_TrackerHandle(taking: result)" in source
    assert "follow(tracker: try polyglueFromNativeExternal_geo_TrackerHandle(retaining: arg1))" in source


def test_a_resource_reaches_objc_as_its_host_class(tmp_path):
    output = generate_resource(tmp_path, "objc") / "objc"
    conversions = (output / "records-private.h").read_text(encoding="utf-8")
    hikes = (output / "geo-hikes.mm").read_text(encoding="utf-8")

    assert "- (nullable APPGeoPoint *)follow:(APPGeoPoint *)" in read_header(output / "geo-hikes.h")
    assert "return host(ObjcInterface<geo_tracker_table>::adopt(owner));" in conversions and "return host(polyglue::ObjcInterface<geo_tracker_table>::retain(value));" in conversions
    assert "return capture.lend(polyglue::ObjcInterface<geo_tracker_table>::lend(representation, nullptr));" in conversions
    assert "::adopt(result) : nil;" in hikes and "::adopt(*result);" in hikes and "capture.requireObject(value, [APPGeoPoint class]);" in conversions


OBJC_TARGET = "  objc:\n    type: APPGeoPoint\n    includes: [APPGeoPoint.h]\n    adapter: {type: APPGeoPointAdapter, includes: [APPGeoPointAdapter.h], to_representation: toRepresentation, from_representation: fromRepresentation}\n"


def test_objc_converts_external_types_through_its_adapter_and_catches_a_failed_conversion(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + OBJC_TARGET}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  objc: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("objc", output)
    header = (output / "objc/geo-trails.h").read_text(encoding="utf-8")
    visit = (output / "objc/geo-visit.h").read_text(encoding="utf-8")
    conversions = (output / "objc/records-private.h").read_text(encoding="utf-8")
    calls = (output / "objc/geo-trails.mm").read_text(encoding="utf-8")

    assert "- (BOOL)trail:(NSArray<APPGeoPoint *> *)points result:(APPGeoPoint * _Nullable * _Nonnull)result" in header
    assert "@class APPGeoPoint;" in visit and "initWithPoint:(APPGeoPoint *)point" in visit
    assert "#import <APPGeoPoint.h>\n#import <APPGeoPointAdapter.h>\n" in conversions
    assert "APPGeoPoint *host = [APPGeoPointAdapter fromRepresentation:representation error:nil];" in conversions and "return host(polyglue::ObjcConversion<geo_geo_point_value>::toObjc(value));" in conversions
    assert "GeoGeoPointValue *representation = [APPGeoPointAdapter toRepresentation:value error:nil];" in conversions
    assert "capture.requireObject(value, [APPGeoPoint class]);" in conversions
    assert "- (nullable APPGeoPoint *)visit:(GeoVisit *)arg1 error:(NSError * _Nullable * _Nullable)error {\n    try {" in calls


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
    trails = (source / "geo_trails.dart").read_text(encoding="utf-8")
    visit = (source / "geo_visit.dart").read_text(encoding="utf-8")
    pubspec = (output / "dart/pubspec.yaml").read_text(encoding="utf-8")

    assert "import 'package:maps/geo_point.dart';" in trails and "geo_point_adapter" not in trails and "geo_geo_point_value" not in trails
    assert "GeoPoint? trail(List<GeoPoint> points);" in trails
    assert "import 'package:maps/geo_point_adapter.dart';" in visit and "import 'package:polyglue_support/external_conversion.dart';" in visit and "import 'geo_geo_point_value.dart';" in visit
    assert "convertExternal(() => GeoPointAdapter.fromRepresentation(" in visit and "convertExternal(() => GeoPointAdapter.toRepresentation(" in visit
    assert "  maps:\n    path: ../../maps\n" in pubspec
    assert (output / "dart-support/lib/external_conversion.dart").is_file()


# Dart copies the text of a representation in both directions, so its adapter also converts one that owns storage.
def test_a_dart_adapter_converts_a_representation_that_owns_text(tmp_path):
    write_dart_app(tmp_path)
    label = LABEL + DART_TARGET.replace("GeoPoint", "Label").replace("geo_point", "label")
    config = write_module(tmp_path / "geo", {"types/label.yaml": label}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  dart:\n    implementations: ../maps/lib/label_adapter.dart\n")
    (tmp_path / "maps/lib/label_adapter.dart").write_text("final class LabelAdapter {}\n", encoding="utf-8")
    (tmp_path / "geo/geo.idl").write_text(IDL + "\nrecord LabelValue {\n    text: string;\n}\n\ninterface Signs {\n    next(label: Label): Label;\n}\n", encoding="utf-8")

    Compiler.from_file(config).generate("dart", tmp_path / "out")
    adapter = (tmp_path / "out/dart/lib/src/geo_signs_adapter.dart").read_text(encoding="utf-8")

    assert "writeLabelValue(convertExternal(() => LabelAdapter.toRepresentation(polyglueArg1)), input, 0, inputValues, PolyGlueStatus.invalidArgument);" in adapter
    assert "convertExternal(() => LabelAdapter.fromRepresentation(readLabelValue(output, 0, outputValues)))" in adapter


def test_an_objc_adapter_captures_the_text_of_a_representation_with_the_call(tmp_path):
    label = LABEL.replace(CPP_TARGET, EXPOSED_CPP) + OBJC_TARGET.replace("GeoPoint", "Label")
    config = write_module(tmp_path / "geo", {"types/label.yaml": label}, targets="targets:\n  cpp: {}\n  kotlin: {}\n  objc: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL + LABEL_USE, encoding="utf-8")

    Compiler.from_file(config).generate("objc", tmp_path / "out")
    conversions = (tmp_path / "out/objc/records-private.h").read_text(encoding="utf-8")
    calls = (tmp_path / "out/objc/geo-signs.mm").read_text(encoding="utf-8")

    assert "static APPLabel *toObjc(geo_label_value_owned value);" in conversions and "static geo_label_value fromObjc(APPLabel *value, ObjcValues& capture);" in conversions
    assert "return submit(resultCookie, polyglue::ObjcExternalGeoGeoLabel::fromObjc(value, capture));" in calls


FOREIGN_ADAPTER = ("  dart: {}\n", "IMPLEMENTATION_LIBRARY", "External type geo.GeoPoint imports package:maps/geo_point.dart, package:maps/geo_point_adapter.dart for its dart adapter")
WEB_BLOCK = "  dart:\n    implementations: ../maps/lib/geo_point_adapter.dart\n    web: true\n"
WEB_ADAPTER = (WEB_BLOCK + "  wasm: {}\n", "NATIVE_UNSUPPORTED", "Dart Web calls the generated JavaScript module, where external type geo.GeoPoint has a wasm adapter. Set targets.wasm.expose_representation in types/geo-point.yaml")


@pytest.mark.parametrize(("blocks", "code", "message"), [FOREIGN_ADAPTER, WEB_ADAPTER])
def test_a_dart_adapter_comes_from_the_app_package_and_the_web_module_exposes_the_representation(tmp_path, blocks, code, message):
    write_dart_app(tmp_path)
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + DART_TARGET + WASM_TARGET}, targets="targets:\n  cpp: {}\n  kotlin: {}\n" + blocks)
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")

    with pytest.raises(SemanticError, match=message) as raised:
        Compiler.from_file(config).generate("dart", tmp_path / "out")

    assert raised.value.code == code


WASM_TARGET = "  wasm:\n    type: GeoPoint\n    imports: [./geo-point.mjs]\n    adapter: {type: GeoPointAdapter, imports: [./geo-point-adapter.mjs], to_representation: toRepresentation, from_representation: fromRepresentation}\n"
WASM_BLOCK = "targets:\n  cpp: {}\n  kotlin: {}\n  wasm: {}\n"


def test_javascript_converts_external_types_and_its_declarations_name_the_host_type(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + WASM_TARGET}, targets=WASM_BLOCK)
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("wasm", output)
    script = (output / "geo.mjs").read_text(encoding="utf-8")
    types = (output / "geo.d.mts").read_text(encoding="utf-8")

    assert 'import { GeoPointAdapter } from "./geo-point-adapter.mjs";' in script and 'from "./geo-point.mjs"' not in script
    assert 'import type { GeoPoint } from "./geo-point.mjs";' in types and "GeoPointAdapter" not in types
    assert "trail(points: globalThis.ReadonlyArray<GeoPoint>): GeoPoint | null;" in types
    assert "polyglueWriteGeoPointValue(convertExternal(() => GeoPointAdapter.toRepresentation(value.point)), words, offset + 0" in script
    assert "adaptExternal(polyglueReadGeoPointValue(words, offset + 0), (representation) => GeoPointAdapter.fromRepresentation(representation))" in script
    assert (output / "support/wasm/external-conversion.mjs").is_file()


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
    source = (output / "python/geo/bindings.py").read_text(encoding="utf-8")
    compile(source, "bindings.py", "exec")

    assert "\nimport maps.geo_point as polyglue_host_0\n" in source
    assert "\nimport maps.geo_point_adapter" not in source and "\n    import maps.geo_point_adapter as adapter\n" in source
    assert 'point: "polyglue_host_0.GeoPoint"' in source
    assert 'def trail(points: "polyglue_collections.Sequence[polyglue_host_0.GeoPoint]") -> "polyglue_host_0.GeoPoint | None":' in source.replace("self, ", "")
    assert "polyglue_write_geo_geo_point_value(polyglue_to_representation_geo_GeoPoint(value.point), words, values, offset + 0)" in source
    assert "point=polyglue_from_representation_geo_GeoPoint(polyglue_read_geo_geo_point_value(words, values, offset + 0))" in source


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
    trails = (output / "csharp/Trails.cs").read_text(encoding="utf-8")
    visit = (output / "csharp/Visit.cs").read_text(encoding="utf-8")
    codecs = (output / "csharp/PolyGlueCodecs.cs").read_text(encoding="utf-8")

    assert "global::App.Maps.GeoPoint? Trail(global::System.Collections.Generic.IReadOnlyList<global::App.Maps.GeoPoint> points);" in trails
    assert "public global::App.Maps.GeoPoint Point { get; }" in visit and "Point = point;" in visit
    assert "PolyGlueConversion.Convert<global::App.Maps.GeoPoint, global::Geo.GeoPointValue>(global::App.Maps.GeoPointAdapter.ToRepresentation, value.Point);" in codecs
    assert "new global::Geo.Visit(global::PolyGlue.PolyGlueConversion.Convert<global::Geo.GeoPointValue, global::App.Maps.GeoPoint>(global::App.Maps.GeoPointAdapter.FromRepresentation, PolyGlueCodecs.ReadGeoPointValue(words, offset + 0, values)))" in codecs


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


def test_dart_web_converts_external_types_between_the_page_module_and_the_app_type(tmp_path):
    write_dart_app(tmp_path)
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR + DART_TARGET + "  wasm: {expose_representation: true}\n"}, targets="targets:\n  cpp: {}\n  kotlin: {}\n" + WEB_BLOCK + "  wasm: {}\n")
    (tmp_path / "geo/geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")

    Compiler.from_file(config).generate("dart", tmp_path / "out")
    web = "".join(path.read_text(encoding="utf-8") for path in sorted((tmp_path / "out/dart/lib/src").glob("web/*.dart")))

    assert "convertExternal(() => GeoPointAdapter.toRepresentation(" in web and "convertExternal(() => GeoPointAdapter.fromRepresentation(" in web
    assert "representationValue<" in web
    assert "import 'package:maps/geo_point_adapter.dart';" in web


# The app compiles its Swift adapters into the generated module, against modules the generated package cannot name.
def test_a_swift_module_with_adapters_is_not_a_package_of_its_own(tmp_path):
    targets = "targets:\n  cpp: {}\n  kotlin: {}\n  swift: {}\n"
    adapted = write_module(tmp_path / "adapted", {"types/geo-point.yaml": DESCRIPTOR + SWIFT_TARGET}, targets=targets)
    exposed = write_module(tmp_path / "exposed", {"types/geo-point.yaml": DESCRIPTOR + "  swift: {expose_representation: true}\n"}, targets=targets)

    for config, packaged in ((adapted, False), (exposed, True)):
        (config.parent / "geo.idl").write_text(IDL + JVM_USE, encoding="utf-8")
        output = tmp_path / f"out-{config.parent.name}"
        Compiler.from_file(config).generate("swift", output)
        assert (output / "Package.swift").exists() is packaged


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


# The app's own type holds the value on these targets, so the bindings compare, copy and require it as an object, whatever scalar or bytes it converts to.
def test_jvm_records_hold_a_host_type_over_a_scalar_or_bytes_as_an_object(tmp_path):
    java = generate_scalars(tmp_path / "java", "java", data="bytes")
    leg = (java / "java/geo/Leg.java").read_text(encoding="utf-8")

    assert "java.util.Objects.equals(storedLength, that.storedLength)" in leg and "java.util.Objects.equals(storedData, that.storedData)" in leg
    assert 'java.util.Objects.requireNonNull(length, "length")' in leg and "doubleToLongBits" not in leg and "clone()" not in leg

    kotlin = generate_scalars(tmp_path / "kotlin", "kotlin", data="bytes")
    leg = (kotlin / "kotlin/geo/Leg.kt").read_text(encoding="utf-8")
    found = (kotlin / "kotlin/geo/Found.kt").read_text(encoding="utf-8")

    assert "public data class Leg(" in leg and "toBits" not in leg and "copyOf" not in leg
    assert "public data class `Raw`(val value: app.Data) : Found()" in found


# A record copies bytes it is given, but the app's own type over bytes is an object the adapter reads.
def test_dart_records_hold_a_host_type_over_bytes_as_an_object(tmp_path):
    output = generate_scalars(tmp_path, "dart", data="bytes", extra="record Roll { first: optional<Data>; raw: bytes; }\n") / "dart/lib/src"
    leg = (output / "geo_leg.dart").read_text(encoding="utf-8")
    roll = (output / "geo_roll.dart").read_text(encoding="utf-8")
    found = (output / "geo_found.dart").read_text(encoding="utf-8")

    assert "final Data data;" in leg and "Uint8List" not in leg and "sameBytes" not in leg
    assert "final Data? first;" in roll and "_raw = Uint8List.fromList(raw)" in roll
    assert "snapshotResultValue" not in found


# A declaration names only the app's type, and an adapter library that only converts names neither the app's type nor the enum it converts to.
def test_dart_files_import_only_the_types_they_name_of_a_host_type(tmp_path):
    extra = "callback Follow(): Data;\ninterface Diary { next(day: Data, last: optional<Data>): Stream<Data>; }\ninterface Album +cpp { static keep(mode: Mode): void; }\n"
    output = generate_scalars(tmp_path, "dart", data="date", extra=extra) / "dart/lib/src"
    diary = (output / "geo_diary.dart").read_text(encoding="utf-8")
    follow = (output / "geo_follow_adapter.dart").read_text(encoding="utf-8")
    album = (output / "geo_album_adapter.dart").read_text(encoding="utf-8")

    assert "polyglue_date.dart" not in diary and "package:app/hosts.dart" in diary
    assert "package:app/adapters.dart" in follow and "package:app/hosts.dart" not in follow
    assert "ModeAdapter.to(" in album and "geo_mode_value.dart" not in album


# The app decides whether its class can be copied, so a property keeps the object it is given, and a result of the app's type has a name of its own.
def test_objc_never_copies_a_host_type_over_bytes_or_text(tmp_path):
    extra = "interface Lab +cpp { static plain(value: bytes): Result<bytes, bytes>; static own(value: Data): Result<Data, Data>; static async mode(): Mode; }\n"
    output = generate_scalars(tmp_path, "objc", data="bytes", extra=extra) / "objc"
    header = read_header(output / "geo-leg.h")
    leg = (output / "geo-leg.mm").read_text(encoding="utf-8")
    lab = (output / "geo-lab.mm").read_text(encoding="utf-8")

    assert "readonly, strong) APPData *data;" in header
    assert "initWithBytes" not in leg
    assert "@interface GeoBytesBytesResult " in read_header(output / "geo-result-5-bytes-bytes.h")
    assert "@interface GeoDataDataResult " in read_header(output / "geo-result-17-external-geo-data-external-geo-data.h")
    assert "static_cast<APPMode *>" not in lab and "::toObjc(*result)" in lab


def test_swift_calls_carry_a_host_type_over_a_scalar_as_its_c_value(tmp_path):
    source = (generate_scalars(tmp_path, "swift", data="int32") / "geo.swift").read_text(encoding="utf-8")

    assert "func add(length: App.Celsius, detour: App.Celsius?) throws -> App.Celsius" in source
    assert "_ arg1: Swift.Double, _ arg2: geo_optional_external_geo_celsius" in source and "_ arg1: App.Celsius" not in source
    assert "PolyGlueResult<Leg, App.Mode>" in source and "Swift.Result<Leg, App.Mode>" not in source


def test_objc_holds_a_host_type_over_a_scalar_as_an_object_its_adapter_reads_from_a_number(tmp_path):
    output = generate_scalars(tmp_path, "objc", data="int32") / "objc"
    header = read_header(output / "geo-leg.h")
    leg = (output / "geo-leg.mm").read_text(encoding="utf-8")
    conversions = (output / "records-private.h").read_text(encoding="utf-8")
    calls = read_header(output / "geo-meter.h")

    assert "nullable, strong) APPCelsius *detour" in header and "NSNumber" not in header
    assert "doubleValue" not in leg and "!= 0" not in leg
    assert "APPCelsius *host = [APPCelsiusAdapter from:representation error:nil];" in conversions and "return host(@(value));" in conversions
    assert "NSNumber *representation = [APPOpenAdapter to:value error:nil];" in conversions and "return capture.captureBoolean(representation);" in conversions
    assert "capture.captureNominal<geo_mode_value>(representation, polyglue_private_valid_geo_mode_value)" in conversions
    assert "- (nullable APPCelsius *)add:(APPCelsius *)" in calls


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
def write_importer(root: Path, descriptor_text: str, target: str, settings: str) -> Path:
    write_module(root / "geo", {"types/geo-point.yaml": descriptor_text}, targets=f"targets:\n  {target}: {settings}\n")
    (root / "geo/geo.idl").write_text(IDL + "\n" + SPAN, encoding="utf-8")
    roads = root / "roads"
    roads.mkdir()
    (roads / "roads.idl").write_text(ROADS, encoding="utf-8")
    config = roads / "module.yaml"
    config.write_text(f"module: {{name: roads}}\nsources: [roads.idl]\ndependencies:\n  geo: {{path: ../geo/module.yaml}}\ntargets:\n  {target}: {settings}\n", encoding="utf-8")
    return config


def test_a_cpp_conversion_that_reaches_an_adapter_through_another_record_can_throw(tmp_path):
    config = write_importer(tmp_path, DESCRIPTOR, "cpp", "{include_prefix: x}")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    header = read_header(output / "include/x/roads.hpp")

    assert "static ::roads::Road fromNative(const roads_road& value) {" in header
    assert "const auto start = [&](::polyglue::abi::Token* operation) {" in header
    submit = header[header.index("const auto submit") : header.index("auto completionOwner")]
    assert "} catch (...) {" in submit
    assert "(void)completionOwner.fail(error.status(), error.what());" in header


# Swift adapters are internal to the module that owns the external type, so an importing module calls the package functions of the owner.
def test_a_swift_module_leaves_an_imported_external_type_to_the_module_that_owns_it(tmp_path):
    config = write_importer(tmp_path, DESCRIPTOR + SWIFT_TARGET, "swift", "{}")
    (tmp_path / "roads/roads.idl").write_text("import geo.GeoPoint;\n\nrecord Stop {\n    point: GeoPoint;\n}\n\ninterface Planner +cpp {\n    next(stop: Stop): GeoPoint;\n}\n", encoding="utf-8")

    Compiler.from_file(tmp_path / "geo/module.yaml").generate("swift", tmp_path / "owner")
    Compiler.from_file(config).generate("swift", tmp_path / "importer")
    owner = (tmp_path / "owner/geo.swift").read_text(encoding="utf-8")
    importer = (tmp_path / "importer/roads.swift").read_text(encoding="utf-8")

    assert "try GeoPointAdapter.toRepresentation(value)" in owner and "import MapsAdapters" in owner
    assert "GeoPointAdapter" not in importer and "import MapsAdapters" not in importer
    assert "import Maps\n" in importer


# An importing module sees the private Objective-C headers of the module it imports, so each module names its converters after itself.
def test_objc_modules_that_share_an_external_type_name_their_converters_apart(tmp_path):
    config = write_importer(tmp_path, DESCRIPTOR + OBJC_TARGET, "objc", "{include_prefix: x}")
    (tmp_path / "roads/roads.idl").write_text("import geo.GeoPoint;\n\nrecord Stop {\n    point: GeoPoint;\n}\n", encoding="utf-8")

    Compiler.from_file(tmp_path / "geo/module.yaml").generate("objc", tmp_path / "owner")
    Compiler.from_file(config).generate("objc", tmp_path / "importer")
    owner = (tmp_path / "owner/objc/records-private.h").read_text(encoding="utf-8")
    importer = (tmp_path / "importer/objc/records-private.h").read_text(encoding="utf-8")

    assert "class ObjcExternalGeoGeoGeoPoint {" in owner
    assert '#import "geo-private.h"' in importer and "class ObjcExternalRoadsGeoGeoPoint {" in importer


def test_a_record_that_holds_an_optional_host_type_derives_no_equality(tmp_path):
    config = write_module(tmp_path / "geo", {"types/geo-point.yaml": DESCRIPTOR})
    (tmp_path / "geo/geo.idl").write_text(IDL + "\nrecord Visit {\n    point: optional<GeoPoint>;\n}\n\nrecord Tree {\n    point: GeoPoint;\n    children: list<Tree>;\n}\n", encoding="utf-8")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("cpp", output)
    header = read_header(output / "geo.hpp")

    for name in ("Visit", "Tree"):
        body = header[header.index(f"struct {name} {{") : header.index("};", header.index(f"struct {name} {{"))]
        assert "operator==" not in body


def test_the_java_codecs_of_an_importing_module_use_the_adapters_of_the_records_they_copy(tmp_path):
    config = write_importer(tmp_path, DESCRIPTOR.replace("  kotlin:", "  java:"), "java", "{include_prefix: x}")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("java", output)
    sources = (output / "java/roads/PolyGlueCodecs.java").read_text(encoding="utf-8")

    assert "com.app.maps.GeoPointAdapter.fromRepresentation(" in sources and "com.app.maps.GeoPointAdapter.toRepresentation(" in sources


def test_swift_conversions_of_an_importing_module_throw_when_a_record_reaches_an_adapter(tmp_path):
    config = write_importer(tmp_path, DESCRIPTOR.replace("  kotlin:", "  swift:"), "swift", "{}")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("swift", output)
    source = (output / "roads.swift").read_text(encoding="utf-8")

    assert "package func polyglueToNative(_ value: Road) throws -> roads_road {" in source and "span: try polyglueToNative(value.span)" in source
    assert "package func polyglueFromNative(_ value: roads_road) throws -> Road {" in source and "span: try polyglueFromNative(value.span)" in source


def test_objc_calls_of_an_importing_module_catch_a_conversion_that_reaches_an_adapter(tmp_path):
    descriptor_text = DESCRIPTOR.replace("  kotlin:", "  objc:").replace("imports: [com.app.maps.GeoPoint, com.app.maps.GeoPointAdapter]", "includes: [GeoPoint.h]").replace("com.app.maps.", "")
    config = write_importer(tmp_path, descriptor_text, "objc", "{include_prefix: x}")
    output = tmp_path / "out"

    Compiler.from_file(config).generate("objc", output)
    source = (output / "objc/roads-planner.mm").read_text(encoding="utf-8")
    widen = source[source.index("widen") :]

    assert "} catch (const polyglue::RuntimeError& failure) {" in widen
