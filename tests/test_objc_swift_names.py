from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = """
record Order { count: int32; }
enum Mode { Idle = 0, Busy = 1 }
@objc.name("CrateProtocol") interface Shelf { size(): int32; }
interface AuditProtocol { check(): int32; }
interface Store { read(order: Order): Mode; }
"""


def headers(path: Path, swift_names: str | None) -> str:
    path.mkdir()
    (path / "demo.idl").write_text(SOURCE, encoding="utf-8")
    flags = f"\n    swift_names: {swift_names}" if swift_names is not None else ""
    (path / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  objc:\n    prefix: DEM\n    naming:\n      interfaces: {{suffix: Protocol}}\n      records: {{prefix: Model}}{flags}\n", encoding="utf-8")
    Compiler.from_file(path / "module.yaml").generate("objc", path / "out")
    return "\n".join(header.read_text(encoding="utf-8") for header in sorted((path / "out/objc").glob("*.h")))


def test_swift_names_drop_only_the_affixes_objective_c_naming_added(tmp_path):
    text = headers(tmp_path / "default", None)

    assert "@protocol DEMStoreProtocol" in text
    assert "NS_SWIFT_NAME(Store)\n@protocol DEMStoreProtocol" in text
    assert "NS_SWIFT_NAME(Order)\n__attribute__((objc_subclassing_restricted))\n@interface DEMModelOrder" in text
    assert "NS_SWIFT_NAME(StoreService)" in text
    assert "} NS_SWIFT_NAME(Mode);" in text
    assert "NS_SWIFT_NAME(CrateProtocol)\n@protocol DEMCrateProtocol" in text
    assert "NS_SWIFT_NAME(AuditProtocol)\n@protocol DEMAuditProtocolProtocol" in text


def test_keeping_the_prefix_or_the_suffix_keeps_it_on_the_swift_name(tmp_path):
    prefix = headers(tmp_path / "prefix", "{remove_prefix: false}")
    suffix = headers(tmp_path / "suffix", "{remove_suffix: false}")

    assert "NS_SWIFT_NAME(DEMStore)\n@protocol DEMStoreProtocol" in prefix
    assert "NS_SWIFT_NAME(DEMModelOrder)" in prefix
    assert "} NS_SWIFT_NAME(DEMMode);" in prefix
    assert "NS_SWIFT_NAME(StoreProtocol)\n@protocol DEMStoreProtocol" in suffix
    assert "NS_SWIFT_NAME(Order)" in suffix


def test_disabling_swift_names_removes_only_the_importer_metadata(tmp_path):
    enabled = headers(tmp_path / "enabled", None)
    disabled = headers(tmp_path / "disabled", "{enabled: false}")

    assert "NS_SWIFT_NAME" not in disabled
    assert "NS_SWIFT_ASYNC_NAME" not in disabled
    assert "@protocol DEMStoreProtocol" in disabled
    assert disabled.count("\n") < enabled.count("\n")
    assert "swift_error(nonnull_error)" in disabled


def test_swift_name_flags_must_be_booleans(tmp_path):
    with pytest.raises(SemanticError) as raised:
        headers(tmp_path / "bad", "{enabled: yes please}")

    assert "targets.objc.swift_names.enabled must be true or false" in str(raised.value)
