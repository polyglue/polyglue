from pathlib import Path

import pytest
from native_headers import read_header

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = """
@platform.apple(ios: "15.0", macos: "12.0")
record Frame { width: int32; }

@platform.apple(macos: "13.0")
interface Camera {
    @platform.apple(ios: "17.0", macos: "14.0")
    capture(frame: Frame): Frame;
    @platform.apple(macos: "13.0")
    size(): int32;
    reset(): void;
}
"""


def generate(path: Path, target: str, source: str = SOURCE) -> Path:
    path.mkdir(exist_ok=True)
    (path / "demo.idl").write_text(source, encoding="utf-8")
    (path / "module.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    Compiler.from_file(path / "module.yaml").generate(target, path / target)
    return path / target


def test_swift_availability_intersects_members_with_their_interface(tmp_path):
    swift = (generate(tmp_path, "swift") / "demo.swift").read_text(encoding="utf-8")

    assert "@available(iOS 15.0, macOS 12.0, visionOS 1.0, *)\npublic struct Frame" in swift
    assert "@available(macOS 13.0, *)\npublic protocol Camera" in swift
    assert "    @available(iOS 17.0, macOS 14.0, visionOS 1.0, *)\n    func capture(" in swift
    assert "    @available(macOS 13.0, *)\n    func size(" in swift
    assert "    @available(macOS 13.0, *)\n    func reset(" in swift
    assert swift.count("guard #available(") == 1
    assert "guard #available(iOS 17.0, macOS 14.0, *) else {\n        return POLYGLUE_UNAVAILABLE_PLATFORM\n    }" in swift


def test_objective_c_declarations_carry_api_available(tmp_path):
    root = generate(tmp_path, "objc") / "objc"
    headers = "\n".join(path.read_text(encoding="utf-8") for path in sorted(root.glob("*.h")))

    assert "API_AVAILABLE(ios(15.0), macos(12.0), tvos(9.0), visionos(1.0), watchos(2.0))\nNS_SWIFT_NAME(Frame)" in headers
    assert "API_AVAILABLE(macos(13.0))\nNS_SWIFT_NAME(Camera)" in headers


def test_other_targets_ignore_apple_availability(tmp_path):
    header = read_header(generate(tmp_path, "cpp") / "demo.hpp")

    assert "available" not in header.lower()


def test_a_member_cannot_claim_wider_availability_than_its_interface(tmp_path):
    source = SOURCE.replace('@platform.apple(macos: "13.0")\n    size()', '@platform.apple(macos: "12.0")\n    size()')

    with pytest.raises(SemanticError) as raised:
        generate(tmp_path, "swift", source)

    assert raised.value.code == "PLATFORM_AVAILABILITY"
    assert "macos 12.0 is wider than its interface and the types it uses, which need macos 13.0" in str(raised.value)


DEPENDENCIES = """
@platform.apple(ios: "18.0")
record Frame { width: int32; }

record Album { cover: Frame; }

@platform.apple(macos: "14.0")
interface Device { name(): string; }

interface Camera : Device {
    capture(album: Album): int32;
    @platform.apple(ios: "19.0")
    size(): int32;
}
"""


# A declaration needs what it uses: a record the types of its fields, an interface its base and an operation the types of its signature.
def test_swift_availability_follows_fields_bases_and_signatures(tmp_path):
    swift = (generate(tmp_path, "swift", DEPENDENCIES) / "demo.swift").read_text(encoding="utf-8")

    assert "@available(iOS 18.0, visionOS 1.0, *)\npublic struct Frame" in swift
    assert "@available(iOS 18.0, visionOS 1.0, *)\npublic struct Album" in swift
    assert "@available(macOS 14.0, *)\npublic protocol Camera" in swift
    assert "    @available(iOS 18.0, macOS 14.0, visionOS 1.0, *)\n    func capture(" in swift
    assert "    @available(iOS 19.0, macOS 14.0, visionOS 1.0, *)\n    func size(" in swift
    assert "guard #available(iOS 18.0, macOS 14.0, *) else {" in swift


def test_a_record_cannot_claim_wider_availability_than_its_fields(tmp_path):
    source = DEPENDENCIES.replace("record Album {", '@platform.apple(ios: "17.0")\nrecord Album {')

    with pytest.raises(SemanticError) as raised:
        generate(tmp_path, "swift", source)

    assert raised.value.code == "PLATFORM_AVAILABILITY"
    assert "ios 17.0 is wider than the declarations it uses, which need ios 18.0" in str(raised.value)


# A record that lists itself ends the walk at its own declaration instead of looping.
def test_a_record_that_lists_itself_resolves_its_availability(tmp_path):
    source = '@platform.apple(ios: "18.0")\nrecord Branch { name: string; children: list<Branch>; }\nrecord Tree { root: Branch; }\n'
    header = read_header(generate(tmp_path, "cpp", source) / "demo.hpp")

    assert "struct Tree" in header


GUARDED = """
@platform.apple(ios: "18.0")
record Frame { width: int32; }

interface Camera +objc {
    capture(frame: Frame): int32;
    size(): int32;
}

interface Lens +objc {
    async focus(frame: Frame): int32;
}

interface Zoom : Camera {
    level(): int32;
}
"""


# Objective-C declares a method's availability on its selector, and an entry narrower than its interface checks the running system before an annotated inner entry enters the implementation.
def test_objective_c_methods_carry_availability_and_guard_their_entries(tmp_path):
    root = generate(tmp_path, "objc", GUARDED) / "objc"
    headers = "\n".join(path.read_text(encoding="utf-8") for path in sorted(root.glob("*.h")))
    sources = "\n".join(path.read_text(encoding="utf-8") for path in sorted(root.glob("*.mm")))

    assert "API_AVAILABLE(ios(18.0), tvos(9.0), visionos(1.0), watchos(2.0)) NS_SWIFT_NAME(capture(" in headers
    assert sources.count("if (@available(iOS 18.0, *)) {\n            return provideDemoCameraCaptureAvailable(cookie, arg1, result, details);") == 2
    assert "API_AVAILABLE(ios(18.0), tvos(9.0), visionos(1.0), watchos(2.0)) static ::polyglue::abi::Status POLYGLUE_CALL provideDemoCameraCaptureAvailable(void *cookie, demo_frame arg1, int32_t *result, ::polyglue::abi::ErrorDetails **details) noexcept {" in sources
    assert "provideDemoCameraSizeAvailable" not in sources
    assert "if (@available(iOS 18.0, *)) {\n            return provideDemoLensFocusAvailable(cookie, completion, execution, arg1);" in sources


# Two spellings of one version are equal, so neither is wider than the other.
def test_a_version_equals_its_form_with_trailing_zeros(tmp_path):
    source = '@platform.apple(ios: "18.0.0")\nrecord Frame { width: int32; }\n@platform.apple(ios: "18")\nrecord Album { cover: Frame; }\n'
    swift = (generate(tmp_path, "swift", source) / "demo.swift").read_text(encoding="utf-8")

    assert "@available(iOS 18, visionOS 1.0, *)\npublic struct Album" in swift or "@available(iOS 18.0.0, visionOS 1.0, *)\npublic struct Album" in swift


REACHED = """
@platform.apple(ios: "18.0")
enum Quality { Draft = 0, Final = 1 }

const Best: Quality = Quality.Final;

record Node { quality: Quality; }

record Box<T> { value: T; }

specialize Box<Node> as NodeBox;

callback Shown(node: Node): void;

interface Viewer +swift +objc {
    show(shown: Shown): void;
    @platform.apple(ios: "16.0")
    title(): string;
    async load(): Node;
}

@platform.apple(ios: "18.0")
interface WideViewer : Viewer +swift +objc {
    width(): int32;
}
"""


# Everything a restricted type reaches is restricted with it, so the bundle compiles for older systems.
def test_every_swift_declaration_that_reaches_a_restricted_type_is_restricted(tmp_path):
    swift = (generate(tmp_path, "swift", REACHED) / "demo.swift").read_text(encoding="utf-8")
    restricted = "@available(iOS 18.0, visionOS 1.0, *)\n"

    assert f"{restricted}public enum Quality" in swift
    assert f"{restricted}public let best" in swift
    assert f"{restricted}public typealias NodeBox" in swift
    assert f"{restricted}package final class polyglue_swift_demo_shown_Closure" in swift
    assert "if #available(iOS 18.0, *), try provider.supports(demo_wide_viewer_contract()" in swift
    assert "    @available(iOS 16.0, visionOS 1.0, *)\n    func title(" in swift
    assert "guard #available(iOS 16.0, *) else {" in swift


# An inherited member of a narrower interface is never offered more widely than that interface.
def test_a_derived_swift_proxy_narrows_the_members_it_inherits(tmp_path):
    swift = (generate(tmp_path, "swift", REACHED) / "demo.swift").read_text(encoding="utf-8")
    proxy = swift.split("package final class polyglue_swift_demo_wide_viewer_Proxy", 1)[1].split("\n}\n", 1)[0]

    assert "    @available(iOS 18.0, visionOS 1.0, *)\n    package func title(" in proxy
    assert "@available(iOS 16.0" not in proxy


# An importing module restricts what it declares over the types of the module it imports.
def test_a_module_that_imports_a_restricted_type_restricts_its_own_declarations(tmp_path):
    for name, text, extra in (("base", '@platform.apple(ios: "18.0")\nrecord Frame { width: int32; }\n', ""), ("app", "import base.Frame;\nrecord Poster { frame: Frame; }\n", "dependencies:\n  base: {path: ../base/module.yaml}\n")):
        folder = tmp_path / name
        folder.mkdir()
        (folder / f"{name}.idl").write_text(text, encoding="utf-8")
        (folder / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [{name}.idl]\n{extra}", encoding="utf-8")

    Compiler.from_file(tmp_path / "app/module.yaml").generate("swift", tmp_path / "out")

    assert "@available(iOS 18.0, visionOS 1.0, *)\npublic struct Poster" in (tmp_path / "out/app.swift").read_text(encoding="utf-8")
