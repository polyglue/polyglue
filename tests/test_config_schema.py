import json
import re
from pathlib import Path

import pytest

from polyglue.cli import main
from polyglue.config_schema import SETTINGS, schema_document, setting_for
from polyglue.config_yaml import read_config_yaml
from polyglue.naming_policy import CATEGORIES, FILES
from polyglue.semantic_error import SemanticError
from polyglue.source_config import TARGET_KEYS, analyze_source_config

ROOT = Path(__file__).resolve().parents[1]


def write_config(path: Path, text: str) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")
    return path


def documented_settings() -> dict[str, str]:
    documented = {}

    for line in (ROOT / "docs/configuration.md").read_text(encoding="utf-8").splitlines():
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")] if line.startswith("| `") else []

        for key in re.findall(r"`([^`]+)`", cells[0]) if cells else ():
            if key.startswith("polyglue ") or key in (*CATEGORIES, FILES):
                continue

            documented[f"compiler.limits.{key}" if key.startswith("max_") else key] = cells[1]

    return documented


def test_configuration_guide_documents_every_schema_key_with_its_default():
    documented = documented_settings()

    assert set(documented) == {setting.path for setting in SETTINGS}

    for setting in SETTINGS:
        assert documented[setting.path] == setting.rule, setting.path


def test_schema_covers_every_key_the_validation_accepts():
    for target, keys in TARGET_KEYS.items():
        assert setting_for(f"targets.{target}") is not None

        for key in keys | {"output"}:
            if key != "naming":
                assert setting_for(f"targets.{target}.{key}") is not None, (target, key)

    assert setting_for("targets.cpp.naming.methods").type == "string or mapping"
    assert setting_for("targets.swift.templates.overrides.swift/bindings.swift.jinja").path == "targets.<target>.templates.overrides.<template>"
    assert setting_for("targets.rust.output") is None


def test_schema_command_prints_every_setting_as_json(capsys):
    assert main(["schema"]) == 0

    document = json.loads(capsys.readouterr().out)
    assert document == schema_document()
    assert document["format"] == 1
    assert {"path": "sources", "scope": "module", "type": "list<string>", "allowed": "paths or glob patterns relative to the module YAML", "default": ["idl/**/*.idl"], "rule": "`[idl/**/*.idl]`", "merge": "replace"} in document["settings"]


def test_config_command_reports_each_setting_with_its_origin(tmp_path, capsys):
    project = write_config(tmp_path / "polyglue.yaml", "project:\n  name: app\nmodules:\n  - app/module.yaml\n")
    write_config(tmp_path / "app/module.yaml", "module:\n  name: app\ndependencies:\n  shared: {path: ../../" + tmp_path.name + "-outside/module.yaml}\ntargets:\n  cpp:\n    namespace: app::core\n    naming:\n      types: {suffix: Model}\n      methods: snake_case\n  swift: {}\n")
    write_config(tmp_path / "app/idl/app.idl", "record App {}")
    shared = write_config(tmp_path.parent / f"{tmp_path.name}-outside" / "module.yaml", "module: {name: shared}\n")
    write_config(shared.parent / "idl/shared.idl", "record Shared {}")

    assert main(["config", "--config", str(project), "--json"]) == 0
    settings = json.loads(capsys.readouterr().out)

    assert settings["project"] == [{"key": "modules", "value": ["app/module.yaml"], "origin": "polyglue.yaml:3:1"}, {"key": "project.name", "value": "app", "origin": "polyglue.yaml:2:3"}]
    app = {row["key"]: row for row in settings["app"]}
    assert app["targets.cpp.namespace"] == {"key": "targets.cpp.namespace", "value": "app::core", "origin": "app/module.yaml:7:5"}
    assert app["targets.cpp.naming.types"] == {"key": "targets.cpp.naming.types", "value": {"suffix": "Model"}, "origin": "app/module.yaml:9:7"}
    assert app["targets.swift.output"] == {"key": "targets.swift.output", "value": "generated/swift", "origin": "default"}
    assert app["sources"] == {"key": "sources", "value": ["idl/**/*.idl"], "origin": "default"}
    assert {row["key"]: row["origin"] for row in settings["shared"]}["module.name"] == f"{shared.resolve().as_posix()}:1:10"

    assert main(["config", "--config", str(project)]) == 0
    assert 'app: targets.cpp.namespace = "app::core" (app/module.yaml:7:5)' in capsys.readouterr().out


@pytest.mark.parametrize(
    ("text", "line", "column"),
    [
        ("module:\n  name: sample\ntargets:\n  cpp:\n    namespace: 'a::'\n", 5, 5),
        ("module:\n  name: sample\ntargets:\n  swift:\n    prefix: App\n", 5, 5),
        ("module:\n  name: sample\nsources:\n  - main.idl\n  - ''\n", 5, 5),
        ("module:\n  name: sample\ntargets:\n  cpp:\n    naming:\n      methods: {case: kebab}\n", 6, 17),
        ("module:\n  name: sample\ncompiler:\n  limits:\n    max_syntax_depth: 0\n", 5, 5),
        ("module:\n  name: sample\n  version: next\n", 3, 3),
        ("module:\n  name: sample\ntargets:\n  objc:\n    prefix: A__\n", 5, 5),
        ("module:\n  name: sample\ntargets:\n  wasm:\n    output: ../out\n", 5, 5),
        ("[]", 1, 1),
    ],
)
def test_configuration_diagnostics_point_at_the_yaml_key(tmp_path, text, line, column):
    config = write_config(tmp_path / "module.yaml", text)

    with pytest.raises(SemanticError) as raised:
        analyze_source_config(config)

    assert raised.value.code.startswith("CONFIG_")
    assert (raised.value.span.line, raised.value.span.column) == (line, column)


def test_cross_manifest_diagnostics_point_at_the_dependency_or_module_name(tmp_path):
    consumer = write_config(tmp_path / "consumer/module.yaml", "module:\n  name: consumer\ndependencies:\n  shared:\n    path: ../shared/module.yaml\n    version: 2.0.0\n")
    write_config(tmp_path / "shared/module.yaml", "module: {name: shared, version: 1.0.0}")
    project = write_config(tmp_path / "polyglue.yaml", "modules: [one/module.yaml, two/module.yaml]")
    write_config(tmp_path / "one/module.yaml", "module: {name: same}")
    write_config(tmp_path / "two/module.yaml", "module:\n  name: same\n")

    with pytest.raises(SemanticError, match="requires version 2.0.0") as version:
        analyze_source_config(consumer)

    with pytest.raises(SemanticError, match="also belongs to") as owner:
        analyze_source_config(project)

    assert (version.value.span.line, version.value.span.column) == (6, 5)
    assert (owner.value.span.source_name, owner.value.span.line) == ((tmp_path / "two/module.yaml").resolve().as_posix(), 2)


def test_yaml_document_records_key_and_list_item_locations(tmp_path):
    config = write_config(tmp_path / "module.yaml", "module:\n  name: sample\nsources:\n  - a.idl\n")
    document = read_config_yaml(config)

    assert (document.span("module.name").line, document.span("sources.0").line, document.span("sources.0").column) == (2, 4, 5)
    assert (document.span("targets.cpp").line, document.span(None).line) == (1, 1)


def test_config_command_on_a_module_reports_only_that_module(tmp_path, capsys):
    config = write_config(tmp_path / "module.yaml", "module: {name: single}\ntargets: {c: {prefix: single_core}}\n")
    write_config(tmp_path / "idl/single.idl", "record Single {}")

    assert main(["config", "--config", str(config), "--json"]) == 0

    settings = json.loads(capsys.readouterr().out)
    assert list(settings) == ["single"]
    assert {"key": "targets.c.prefix", "value": "single_core", "origin": "module.yaml:2:15"} in settings["single"]


@pytest.mark.parametrize("setting", SETTINGS, ids=lambda setting: setting.path)
def test_no_setting_accepts_null(tmp_path, setting):
    names = {"<target>": "c", "<named>": "cpp", "<files>": "cpp", "<alias>": "shared", "<category>": "types", "<template>": "native/bindings.h.jinja", "<header>": "license"}
    parts = [names.get(part, part) for part in re.sub(r"<template>$", "<template>", setting.path).split(".")]
    lines = [f"{'  ' * depth}{part}:" for depth, part in enumerate(parts)]
    config = write_config(tmp_path / "module.yaml", "\n".join(lines) + " null\n")

    if setting.path.startswith("project.") or setting.path == "modules":
        config.write_text(("" if setting.path == "modules" else "modules: [app/module.yaml]\n") + config.read_text(encoding="utf-8"), encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        analyze_source_config(config)

    assert raised.value.code in ("CONFIG_TYPE", "CONFIG_VALUE"), raised.value
