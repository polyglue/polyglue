from pathlib import Path

import pytest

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
    swift = (generate(tmp_path, "swift") / "polyglue-native.swift").read_text(encoding="utf-8")

    assert "@available(iOS 15.0, macOS 12.0, *)\npublic struct Frame" in swift
    assert "@available(macOS 13.0, *)\npublic protocol Camera" in swift
    assert "    @available(iOS 17.0, macOS 14.0, *)\n    func capture(" in swift
    assert "    @available(macOS 13.0, *)\n    func size(" in swift
    assert "    @available(macOS 13.0, *)\n    func reset(" in swift
    assert swift.count("guard #available(") == 1
    assert "guard #available(iOS 17.0, macOS 14.0, *) else {\n        return POLYGLUE_UNAVAILABLE_PLATFORM\n    }" in swift


def test_objective_c_declarations_carry_api_available(tmp_path):
    root = generate(tmp_path, "objc") / "objc"
    headers = "\n".join(path.read_text(encoding="utf-8") for path in sorted(root.glob("*.h")))

    assert "API_AVAILABLE(ios(15.0), macos(12.0))\nNS_SWIFT_NAME(Frame)" in headers
    assert "API_AVAILABLE(macos(13.0))\nNS_SWIFT_NAME(Camera)" in headers


def test_other_targets_ignore_apple_availability(tmp_path):
    header = (generate(tmp_path, "cpp") / "polyglue-native.hpp").read_text(encoding="utf-8")

    assert "available" not in header.lower()


def test_a_member_cannot_claim_wider_availability_than_its_interface(tmp_path):
    source = SOURCE.replace('@platform.apple(macos: "13.0")\n    size()', '@platform.apple(macos: "12.0")\n    size()')

    with pytest.raises(SemanticError) as raised:
        generate(tmp_path, "swift", source)

    assert raised.value.code == "PLATFORM_AVAILABILITY"
    assert "macos 12.0 is wider than its interface, which needs macos 13.0" in str(raised.value)
