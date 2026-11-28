from pathlib import Path

import pytest

from polyglue.semantic_error import SemanticError
from polyglue.source_frontend import analyze_sources
from polyglue.source_module import SourceModule


def make_module(root: Path, name: str, source: str, dependencies=()) -> SourceModule:
    directory = root / name
    (directory / "idl").mkdir(parents=True)
    (directory / "idl" / "main.idl").write_text(source, encoding="utf-8")
    manifest = directory / "module.yaml"
    manifest.write_text(f"module: {{name: {name}}}", encoding="utf-8")
    return SourceModule(manifest, frozenset(dependencies))


def test_analyzes_selected_transitive_sources_and_binds_imports(tmp_path):
    domain = make_module(tmp_path, "domain", "module domain; record User {}")
    shared = make_module(tmp_path, "shared", "module shared; import domain.User; record Item {}", [("domain",)])
    app = make_module(tmp_path, "app", "module app; import domain.User as Account; import shared.Item; record Store {}", [("shared",)])
    excluded = app.manifest.parent / "idl" / "excluded.idl"
    excluded.write_text("invalid IDL", encoding="utf-8")
    app = SourceModule(app.manifest, app.dependencies, excludes=("idl/excluded.idl",))
    modules = {("app",): app, ("domain",): domain, ("shared",): shared, ("unused",): SourceModule(tmp_path / "missing.yaml")}
    result = analyze_sources(modules, [("app",), ("app",), ("shared",)])
    assert list(result.symbols) == [("app", "Store"), ("domain", "User"), ("shared", "Item")]
    assert [unit.header.name for unit in result.units] == [("app",), ("domain",), ("shared",)]
    assert result.scopes[0].resolve(("Account",), result.units[0].header.span) == ("domain", "User")
    assert result.scopes[0].resolve(("Item",), result.units[0].header.span) == ("shared", "Item")
    assert result.scopes[0].symbols is result.scopes[1].symbols is result.symbols
    assert analyze_sources(dict(reversed(list(modules.items()))), [("shared",), ("app",)]) == result


def test_empty_and_missing_selection(tmp_path):
    with pytest.raises(ValueError, match="Select at least one"):
        analyze_sources({}, [])
    with pytest.raises(SemanticError, match="Unknown selected module: absent") as raised:
        analyze_sources({}, [("absent",)])
    assert raised.value.code == "UNKNOWN_MODULE"


def test_dependency_failures_precede_source_loading(tmp_path):
    module = SourceModule(tmp_path / "missing.yaml", frozenset({("dependency",)}))
    with pytest.raises(SemanticError, match="Missing dependency: root -> dependency"):
        analyze_sources({("root",): module}, [("root",)])
    dependency = SourceModule(tmp_path / "other.yaml", frozenset({("root",)}))
    with pytest.raises(SemanticError, match="Module dependency cycle"):
        analyze_sources({("root",): module, ("dependency",): dependency}, [("root",)])


def test_import_and_duplicate_failures_propagate(tmp_path):
    domain = make_module(tmp_path, "domain", "module domain; record User {}")
    app = make_module(tmp_path, "app", "module app; import domain.User; record Store {}")
    modules = {("app",): app, ("domain",): domain}
    with pytest.raises(SemanticError, match="not a declared dependency"):
        analyze_sources(modules, [("app",), ("domain",)])
    duplicate = app.manifest.parent / "idl" / "duplicate.idl"
    duplicate.write_text("module app; record Store {}", encoding="utf-8")
    with pytest.raises(SemanticError, match="Duplicate declaration: app.Store"):
        analyze_sources(modules, [("app",)])


def test_limits_are_enforced_across_selected_modules(tmp_path):
    domain = make_module(tmp_path, "domain", "module domain; record User {}")
    app = make_module(tmp_path, "app", "module app; record Store {}", [("domain",)])
    modules = {("domain",): domain, ("app",): app}
    with pytest.raises(SemanticError, match="Cumulative source byte limit"):
        analyze_sources(modules, [("app",)], max_total_bytes=35)
    with pytest.raises(SemanticError, match="Resolved declaration limit"):
        analyze_sources(modules, [("app",)], max_declarations=1)
