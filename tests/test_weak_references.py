import re
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def module(root: Path, source: str, targets: str = "cpp: {namespace: app::hub}") -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "main.idl").write_text(source, encoding="utf-8")
    (root / "module.yaml").write_text(f"module: {{name: hub}}\nsources: [main.idl]\ntargets: {{{targets}}}\n", encoding="utf-8")
    return root / "module.yaml"


def test_weak_references_cross_as_weak_tickets_that_c_copies_and_cpp_locks(tmp_path):
    source = "interface Listener { hear(text: string): int32; } record Watch { target: WeakRef<Listener>; backup: optional<WeakRef<Listener>>; } interface Hub { keep(listener: WeakRef<Listener>): void; current(): WeakRef<Listener>; watch(watch: Watch): Watch; }"
    Compiler.from_file(module(tmp_path / "hub", source)).generate("cpp", tmp_path / "out")
    header = (tmp_path / "out/polyglue-native.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "out/polyglue-native.hpp").read_text(encoding="utf-8")

    assert "polyglue_token target;" in header and "polyglue_weak_retain(" in header and "polyglue_weak_clear(" in header
    assert "virtual void keep(::polyglue::WeakRef<Listener> listener) = 0;" in cpp
    assert "::polyglue::detail::WeakRefAbi::retain<::app::hub::Listener>(" in cpp and "::polyglue::detail::WeakRefAbi::token(" in cpp
    assert "struct WeakTraits<::app::hub::Listener> {" in cpp


@pytest.mark.parametrize(
    ("source", "targets", "message"),
    [
        ("interface Listener { hear(): int32; } interface Hub { keep(listener: WeakRef<Listener>): void; }", "kotlin: {}", "WeakRef currently crosses synchronous operations on the C or C++ target"),
        ("interface Listener { hear(): int32; } record Watch { target: WeakRef<Listener>; }", "swift: {}", "WeakRef currently crosses synchronous operations on the C or C++ target"),
        ("interface Listener { hear(): int32; } interface Hub { async keep(listener: WeakRef<Listener>): void; }", "cpp: {}", "WeakRef currently crosses synchronous operations on the C or C++ target"),
        ("enum Fault { Missing = 1 } interface Listener { hear(): int32; } interface Hub { find(): Result<WeakRef<Listener>, Fault>; }", "cpp: {}", "Collections, results and streams of WeakRef are not implemented"),
        ("interface Listener { hear(): int32; } interface Hub { keep(listeners: map<string, WeakRef<Listener>>): void; }", "cpp: {}", "Collections, results and streams of WeakRef are not implemented"),
    ],
)
def test_weak_references_reject_positions_that_are_not_implemented(tmp_path, source, targets, message):
    target = targets.split(":")[0]

    with pytest.raises(SemanticError, match=re.escape(message)):
        Compiler.from_file(module(tmp_path / "hub", source, targets)).validate(target)
