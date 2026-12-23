import json
import os
import re
from pathlib import Path

import pytest
from generated_files import body
from native_headers import header_declarations, read_header

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError
from polyglue.template_catalog import RENDER_MODEL_VERSIONS, builtin_template_ids, template_family

SOURCE = "enum Mode { Idle = 0, Busy = 1 } record Value { mode: Mode; count: uint32; } interface Store { read(): Value; }"

DEPRECATED = '@deprecated("Use Value") record Old { count: uint32; } ' + SOURCE

MODEL = "{# polyglue render-model 1 #}\n"


def module(tmp_path, templates: str) -> Compiler:
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  c:\n    templates: {templates}\n  cpp:\n    templates: {templates}\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(SOURCE, encoding="utf-8")
    return Compiler.from_file(config)


def failure(compiler: Compiler, target: str, output) -> SemanticError:
    with pytest.raises(SemanticError) as raised:
        compiler.generate(target, output)

    return raised.value


def test_an_override_replaces_one_template_and_records_its_hash(tmp_path):
    templates = tmp_path / "templates"
    templates.mkdir()
    custom = templates / "header.jinja"
    custom.write_text(MODEL + "// Custom header.\n{% include 'builtin/native/bindings.hpp.jinja' %}", encoding="utf-8")
    compiler = module(tmp_path, "{overrides: {native/bindings.hpp.jinja: templates/header.jinja}}")
    plain = tmp_path / "plain"

    compiler.generate("cpp", tmp_path / "custom")
    (tmp_path / "module.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate("cpp", plain)

    header = read_header(tmp_path / "custom/demo.hpp")
    assert body(header) == "// Custom header.\n" + body(read_header(plain / "demo.hpp"))
    assert header_declarations(tmp_path / "custom/demo.h") == header_declarations(plain / "demo.h")
    manifest = json.loads((tmp_path / "custom/polyglue-manifest.json").read_text(encoding="utf-8"))
    recorded = manifest["templates"]["native/bindings.hpp.jinja"]
    assert recorded["source"] == "templates/header.jinja"
    builtin = json.loads((plain / "polyglue-manifest.json").read_text(encoding="utf-8"))["templates"]
    assert builtin["native/bindings.hpp.jinja"]["source"] == "builtin/native/bindings.hpp.jinja"
    assert manifest["templates"]["builtin/native/bindings.hpp.jinja"] == builtin["native/bindings.hpp.jinja"]
    assert set(manifest["templates"]) == set(builtin) | {"builtin/native/bindings.hpp.jinja"}

    compiler = module(tmp_path, "{overrides: {native/bindings.hpp.jinja: templates/header.jinja}}")
    compiler.generate("cpp", tmp_path / "custom")
    assert json.loads((tmp_path / "custom/polyglue-manifest.json").read_text(encoding="utf-8")) == manifest

    custom.write_text(MODEL + "// Changed header.\n{% include 'builtin/native/bindings.hpp.jinja' %}", encoding="utf-8")
    compiler.generate("cpp", tmp_path / "custom")
    changed = json.loads((tmp_path / "custom/polyglue-manifest.json").read_text(encoding="utf-8"))
    assert changed["templates"]["native/bindings.hpp.jinja"]["sha256"] != recorded["sha256"]


def test_a_directory_overrides_a_nested_partial_and_keeps_the_rest(tmp_path):
    partial = tmp_path / "custom/native/enums.h.jinja"
    partial.parent.mkdir(parents=True)
    partial.write_text(MODEL + "/* Custom enums. */\n{% include 'builtin/native/enums.h.jinja' %}", encoding="utf-8")
    compiler = module(tmp_path, "{directory: custom}")

    compiler.generate("c", tmp_path / "out")

    header = read_header(tmp_path / "out/demo.h")
    assert (tmp_path / "out/demo/mode.h").read_text(encoding="utf-8").count("/* Custom enums. */") == 1
    assert "demo_mode" in header
    manifest = json.loads((tmp_path / "out/polyglue-manifest.json").read_text(encoding="utf-8"))
    sources = {template: entry["source"] for template, entry in manifest["templates"].items()}
    assert sources["native/enums.h.jinja"] == "custom/native/enums.h.jinja"
    assert sources["builtin/native/enums.h.jinja"] == "builtin/native/enums.h.jinja"
    assert sources["native/bindings.h.jinja"] == "builtin/native/bindings.h.jinja"


def test_disabled_inheritance_uses_only_custom_templates(tmp_path):
    directory = tmp_path / "custom/native"
    directory.mkdir(parents=True)
    (directory / "bindings.h.jinja").write_text(MODEL + "/* {{ plan.module | join('.') }} */\n", encoding="utf-8")
    (directory / "declarations.h.jinja").write_text(MODEL + "/* {{ guard }} */\n", encoding="utf-8")
    (directory / "integration.cmake.jinja").write_text(MODEL + "# {{ module }}\n", encoding="utf-8")
    compiler = module(tmp_path, "{directory: custom, inherit_builtin: false}")

    compiler.generate("c", tmp_path / "out")

    assert body(read_header(tmp_path / "out/demo.h")) == "/* demo */\n"
    error = failure(compiler, "cpp", tmp_path / "cpp")
    assert error.code == "TEMPLATE_MISSING"
    assert "native/declarations.hpp.jinja" in str(error)
    assert not (tmp_path / "cpp").exists()

    (directory / "bindings.h.jinja").write_text(MODEL + "{% include 'builtin/native/enums.h.jinja' %}", encoding="utf-8")
    assert failure(compiler, "c", tmp_path / "builtin").code == "TEMPLATE_MISSING"


@pytest.mark.parametrize(
    ("templates", "message"),
    [
        ("{overrides: {native/missing.jinja: a.jinja}}", "unknown template ID: native/missing.jinja"),
        ("{overrides: {native/bindings.h.jinja: absent.jinja}}", "does not exist"),
        ("{overrides: {native/bindings.h.jinja: folder}}", "must name a regular file"),
        ("{overrides: {native/bindings.h.jinja: ../outside.jinja}}", "relative path inside the module directory"),
        ("{overrides: {native/bindings.h.jinja: link.jinja}}", "must resolve inside the module directory"),
        ("{overrides: {native/bindings.h.jinja: 3}}", "must be a nonempty string"),
        ("{overrides: [a]}", "overrides must be a mapping"),
        ("{directory: a.jinja}", "directory must be a directory"),
        ("{inherit_builtin: yes please}", "inherit_builtin must be true or false"),
        ("{folder: custom}", "Unknown or unsupported targets.c.templates keys: folder"),
    ],
)
def test_invalid_template_settings_fail_before_any_output(tmp_path, templates, message):
    (tmp_path / "a.jinja").write_text("", encoding="utf-8")
    (tmp_path / "folder").mkdir()
    (tmp_path.parent / "outside.jinja").write_text("", encoding="utf-8")
    os.symlink(tmp_path.parent / "outside.jinja", tmp_path / "link.jinja")
    compiler = module(tmp_path, templates)

    error = failure(compiler, "c", tmp_path / "out")

    assert error.code.startswith("CONFIG_")
    assert message in str(error)
    assert not (tmp_path / "out").exists()


def test_a_directory_template_cannot_escape_through_a_symlink(tmp_path):
    directory = tmp_path / "custom/native"
    directory.mkdir(parents=True)
    (tmp_path / "elsewhere.jinja").write_text("escaped", encoding="utf-8")
    os.symlink(tmp_path / "elsewhere.jinja", directory / "bindings.h.jinja")
    compiler = module(tmp_path, "{directory: custom}")

    error = failure(compiler, "c", tmp_path / "out")

    assert error.code == "TEMPLATE_PATH"
    assert not (tmp_path / "out").exists()


@pytest.mark.parametrize(
    ("contents", "code", "message"),
    [
        ("{% if %}", "TEMPLATE_SYNTAX", "native/bindings.h.jinja line 2"),
        ("{{ missing_value }}", "TEMPLATE_RENDER", "'missing_value' is undefined"),
        ("{% include 'native/bindings.h.jinja' %}", "TEMPLATE_RECURSION", "recursive"),
        (b"\xff", "TEMPLATE_SYNTAX", "not valid UTF-8"),
        ("{{ 1 / 0 }}", "TEMPLATE_RENDER", "broken.jinja: ZeroDivisionError"),
        ("{{ 'a' + 1 }}", "TEMPLATE_RENDER", "broken.jinja: TypeError"),
    ],
)
def test_a_broken_custom_template_is_an_error_without_fallback(tmp_path, contents, code, message):
    custom = tmp_path / "broken.jinja"

    if isinstance(contents, bytes):
        custom.write_bytes(contents)
    else:
        custom.write_text(MODEL + contents, encoding="utf-8")

    compiler = module(tmp_path, "{overrides: {native/bindings.h.jinja: broken.jinja}}")

    error = failure(compiler, "c", tmp_path / "out")

    assert error.code == code
    assert message in str(error)
    assert not (tmp_path / "out").exists()


def test_a_traversing_include_is_not_found(tmp_path):
    (tmp_path / "custom").mkdir()
    (tmp_path / "custom/header.jinja").write_text(MODEL + "{% include '../demo.idl' %}", encoding="utf-8")
    compiler = module(tmp_path, "{directory: custom, overrides: {native/bindings.h.jinja: custom/header.jinja}}")

    assert failure(compiler, "c", tmp_path / "out").code == "TEMPLATE_MISSING"


@pytest.mark.parametrize("contents", ["// No declaration.\n", "{# polyglue render-model 7 #}\n"])
def test_a_custom_template_must_declare_the_render_model_of_its_family(tmp_path, contents):
    (tmp_path / "header.jinja").write_text(contents, encoding="utf-8")
    compiler = module(tmp_path, "{overrides: {native/bindings.h.jinja: header.jinja}}")

    error = failure(compiler, "c", tmp_path / "out")

    assert error.code == "TEMPLATE_CONTRACT"
    assert "{# polyglue render-model 1 #}" in str(error) and "native" in str(error)
    assert not (tmp_path / "out").exists()


def test_every_built_in_template_belongs_to_a_versioned_family():
    assert {template_family(template) for template in builtin_template_ids()} == set(RENDER_MODEL_VERSIONS)
    assert template_family("tagged-word-codecs.cpp.jinja") == "native"


def test_the_template_guide_lists_every_built_in_template_and_family_version():
    guide = (Path(__file__).resolve().parents[1] / "docs/templates.md").read_text(encoding="utf-8")
    listed = set(re.findall(r"^\| `([^`]+\.jinja)` \|", guide, re.MULTILINE))
    families = dict(re.findall(r"^\| `([a-z]+)` \| .+ \| (\d+) \|$", guide, re.MULTILINE))

    assert listed == builtin_template_ids()
    assert {family: int(version) for family, version in families.items()} == RENDER_MODEL_VERSIONS


def test_a_cycle_through_several_overrides_names_its_chain(tmp_path):
    (tmp_path / "push.jinja").write_text(MODEL + "{% include 'native/deprecations-pop.jinja' %}", encoding="utf-8")
    (tmp_path / "pop.jinja").write_text(MODEL + "{% include 'native/deprecations-push.jinja' %}", encoding="utf-8")
    compiler = module(tmp_path, "{overrides: {native/deprecations-push.jinja: push.jinja, native/deprecations-pop.jinja: pop.jinja}}")
    (tmp_path / "demo.idl").write_text(DEPRECATED, encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "module.yaml")

    error = failure(compiler, "cpp", tmp_path / "out")

    assert error.code == "TEMPLATE_RECURSION"
    assert "native/deprecations-pop.jinja -> native/deprecations-push.jinja -> native/deprecations-pop.jinja" in str(error)
    assert not (tmp_path / "out").exists()


def test_an_override_includes_or_extends_a_built_in_partial(tmp_path):
    (tmp_path / "push.jinja").write_text(MODEL + "// Pushed by the module.\n{% include 'builtin/native/deprecations-push.jinja' %}", encoding="utf-8")
    (tmp_path / "pop.jinja").write_text(MODEL + "{% extends 'builtin/native/deprecations-pop.jinja' %}", encoding="utf-8")
    compiler = module(tmp_path, "{overrides: {native/deprecations-push.jinja: push.jinja, native/deprecations-pop.jinja: pop.jinja}}")
    (tmp_path / "plain.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(DEPRECATED, encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "module.yaml")

    compiler.generate("cpp", tmp_path / "custom")
    Compiler.from_file(tmp_path / "plain.yaml").generate("cpp", tmp_path / "plain")

    custom = read_header(tmp_path / "custom/demo.hpp")
    plain = read_header(tmp_path / "plain/demo.hpp")
    assert "// Pushed by the module.\n" in custom
    assert body(custom).replace("// Pushed by the module.\n", "") == body(plain)
    templates = json.loads((tmp_path / "custom/polyglue-manifest.json").read_text(encoding="utf-8"))["templates"]
    assert templates["native/deprecations-pop.jinja"]["source"] == "pop.jinja"
    assert templates["builtin/native/deprecations-pop.jinja"]["source"] == "builtin/native/deprecations-pop.jinja"


def test_an_override_broken_after_a_generation_reports_its_syntax(tmp_path):
    custom = tmp_path / "header.jinja"
    custom.write_text(MODEL + "// Custom header.\n", encoding="utf-8")
    compiler = module(tmp_path, "{overrides: {native/bindings.h.jinja: header.jinja}}")
    compiler.generate("c", tmp_path / "out")
    custom.write_text(MODEL + "{% if %}", encoding="utf-8")

    assert failure(compiler, "c", tmp_path / "out").code == "TEMPLATE_SYNTAX"


def test_an_unreadable_directory_template_is_a_template_error(tmp_path, monkeypatch):
    directory = tmp_path / "custom/native"
    directory.mkdir(parents=True)
    (directory / "bindings.h.jinja").write_text(MODEL, encoding="utf-8")
    compiler = module(tmp_path, "{directory: custom}")
    read = Path.read_bytes

    def refuse(path: Path) -> bytes:
        if path.name == "bindings.h.jinja" and "custom" in path.parts:
            raise PermissionError(13, "Permission denied")

        return read(path)

    monkeypatch.setattr(Path, "read_bytes", refuse)

    assert failure(compiler, "c", tmp_path / "out").code == "TEMPLATE_PATH"


def test_an_error_of_the_generator_itself_is_not_blamed_on_a_template(tmp_path, monkeypatch):
    def broken(self, *arguments: object, **named: object) -> str:
        raise TypeError("generator defect")

    monkeypatch.setattr("jinja2.Template.render", broken)

    with pytest.raises(TypeError, match="generator defect"):
        module(tmp_path, "{}").generate("c", tmp_path / "out")
