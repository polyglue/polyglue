from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = "interface Worker { async run(n: int32): int32; } record Crew { lead: Worker; } interface Boss { pick(): Worker; pass(worker: Worker): Worker; crew(worker: Worker): Crew; }"


def module(root: Path, targets: str) -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "main.idl").write_text(SOURCE, encoding="utf-8")
    (root / "module.yaml").write_text(f"module: {{name: crew}}\nsources: [main.idl]\ntargets: {{{targets}}}\n", encoding="utf-8")
    return root / "module.yaml"


def test_cpp_references_interfaces_with_async_operations_through_an_async_proxy(tmp_path):
    Compiler.from_file(module(tmp_path / "crew", "cpp: {namespace: app::crew}")).generate("cpp", tmp_path / "out")
    cpp = (tmp_path / "out/polyglue-native.hpp").read_text(encoding="utf-8")
    header = (tmp_path / "out/polyglue-native.h").read_text(encoding="utf-8")

    assert "virtual ::std::shared_ptr<Worker> pick() = 0;" in cpp
    assert "static ::std::shared_ptr<Worker> wrap(::std::shared_ptr<Provider> provider);" in cpp
    assert "class WorkerProxy final : public ::app::crew::Worker, public ::polyglue::detail::ProviderProxy {" in cpp
    assert "return ::std::make_shared<WorkerProxy>(owner);" in cpp
    assert "polyglue_token lead;" in header


def test_managed_targets_keep_rejecting_references_to_async_interfaces(tmp_path):
    with pytest.raises(SemanticError, match="Native type is not implemented: Worker"):
        Compiler.from_file(module(tmp_path / "crew", "kotlin: {}")).validate("kotlin")
