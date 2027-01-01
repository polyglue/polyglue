import json
import os
import re
from pathlib import Path

import pytest
from generated_files import body
from native_headers import read_api

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError
from polyglue.template_catalog import RENDER_MODEL_VERSIONS, builtin_template_ids, template_family

SOURCE = "enum Mode { Idle = 0, Busy = 1 } record Value { mode: Mode; count: uint32; } interface Store { read(): Value; }"

MODEL = "{# polyglue render-model 1 #}\n"


def module(tmp_path, templates: str) -> Compiler:
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  c:\n    templates: {templates}\n  cpp:\n    templates: {templates}\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(SOURCE, encoding="utf-8")
    return Compiler.from_file(config)


# The templates a bundle used, by the language whose settings choose them.
def recorded(root: Path, target: str) -> dict:
    return json.loads((root / "polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]["demo"][target]["templates"]


def failure(compiler: Compiler, target: str, output) -> SemanticError:
    with pytest.raises(SemanticError) as raised:
        compiler.generate(target, output)

    return raised.value


def test_an_override_replaces_one_template_and_records_its_hash(tmp_path):
    templates = tmp_path / "templates"
    templates.mkdir()
    custom = templates / "header.jinja"
    custom.write_text(MODEL + "// Custom header.\n{% include 'builtin/cpp/record.hpp.jinja' %}", encoding="utf-8")
    compiler = module(tmp_path, "{overrides: {cpp/record.hpp.jinja: templates/header.jinja}}")
    plain = tmp_path / "plain"

    compiler.generate("cpp", tmp_path / "custom")
    (tmp_path / "module.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    generated = Compiler.from_file(tmp_path / "module.yaml").generate("cpp", plain)

    for name in generated:
        before = (plain / name).read_text(encoding="utf-8")
        after = (tmp_path / "custom" / name).read_text(encoding="utf-8")
        assert body(after) == "// Custom header.\n" + body(before) if name == "cpp/demo/Value.hpp" else after == before

    manifest = recorded(tmp_path / "custom", "cpp")
    override = manifest["cpp"]["cpp/record.hpp.jinja"]
    assert override["source"] == "templates/header.jinja"
    builtin = recorded(plain, "cpp")
    assert builtin["cpp"]["cpp/record.hpp.jinja"]["source"] == "builtin/cpp/record.hpp.jinja"
    assert manifest["cpp"]["builtin/cpp/record.hpp.jinja"] == builtin["cpp"]["cpp/record.hpp.jinja"]
    assert set(manifest["cpp"]) == set(builtin["cpp"]) | {"builtin/cpp/record.hpp.jinja"}
    assert manifest["c"] == builtin["c"]

    compiler = module(tmp_path, "{overrides: {cpp/record.hpp.jinja: templates/header.jinja}}")
    compiler.generate("cpp", tmp_path / "custom")
    assert recorded(tmp_path / "custom", "cpp") == manifest

    custom.write_text(MODEL + "// Changed header.\n{% include 'builtin/cpp/record.hpp.jinja' %}", encoding="utf-8")
    compiler.generate("cpp", tmp_path / "custom")
    assert recorded(tmp_path / "custom", "cpp")["cpp"]["cpp/record.hpp.jinja"]["sha256"] != override["sha256"]
    assert "// Changed header.\n" in (tmp_path / "custom/cpp/demo/Value.hpp").read_text(encoding="utf-8")


def test_a_directory_overrides_one_template_and_keeps_the_rest(tmp_path):
    custom = tmp_path / "custom/c/enum.h.jinja"
    custom.parent.mkdir(parents=True)
    custom.write_text(MODEL + "/* Custom enums. */\n{% include 'builtin/c/enum.h.jinja' %}", encoding="utf-8")
    compiler = module(tmp_path, "{directory: custom}")

    compiler.generate("c", tmp_path / "out")

    header = (tmp_path / "out/c/demo/mode.h").read_text(encoding="utf-8")
    assert header.count("/* Custom enums. */") == 1 and "demo_mode" in header
    sources = {template: entry["source"] for template, entry in recorded(tmp_path / "out", "c")["c"].items()}
    assert sources["c/enum.h.jinja"] == "custom/c/enum.h.jinja"
    assert sources["builtin/c/enum.h.jinja"] == "builtin/c/enum.h.jinja"
    assert sources["c/record.h.jinja"] == "builtin/c/record.h.jinja"


# Every target of a module writes the same C++ files, so the templates of C++ reach them in each bundle, and the settings of one language never reach the files of another.
@pytest.mark.parametrize(("language", "custom"), [("c", (True, False)), ("cpp", (False, True))])
def test_the_files_of_a_language_follow_its_own_templates(tmp_path, language, custom):
    module(tmp_path, "{}")
    override = {"c": "c/enum.h.jinja", "cpp": "cpp/enum.hpp.jinja"}[language]
    (tmp_path / "enums.jinja").write_text(MODEL + f"// Custom enums.\n{{% include 'builtin/{override}' %}}", encoding="utf-8")
    (tmp_path / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets: {{{language}: {{templates: {{overrides: {{{override}: enums.jinja}}}}}}}}\n", encoding="utf-8")

    Compiler.from_file(tmp_path / "module.yaml").generate("c", tmp_path / "out")

    files = ("c/demo/mode.h", "cpp/demo/Mode.hpp")
    assert tuple("// Custom enums." in (tmp_path / "out" / name).read_text(encoding="utf-8") for name in files) == custom


def test_disabled_inheritance_uses_only_custom_templates(tmp_path):
    custom = tmp_path / "custom/c/enum.h.jinja"
    custom.parent.mkdir(parents=True)
    custom.write_text(MODEL + "/* {{ guard }} */\n", encoding="utf-8")
    module(tmp_path, "{}")
    (tmp_path / "demo.idl").write_text("enum Mode { Idle = 0 }", encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\ntargets: {c: {templates: {directory: custom, inherit_builtin: false}}}\n", encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "module.yaml")

    compiler.generate("c", tmp_path / "out")

    assert body((tmp_path / "out/c/demo/mode.h").read_text(encoding="utf-8")) == "/* DEMO_MODE_H */\n"

    custom.write_text(MODEL + "{% include 'builtin/c/enum.h.jinja' %}", encoding="utf-8")
    error = failure(compiler, "c", tmp_path / "builtin")
    assert error.code == "TEMPLATE_MISSING" and "builtin/c/enum.h.jinja" in str(error)
    assert not (tmp_path / "builtin").exists()


@pytest.mark.parametrize(
    ("templates", "message"),
    [
        ("{overrides: {native/missing.jinja: a.jinja}}", "unknown template ID: native/missing.jinja"),
        ("{overrides: {c/enum.h.jinja: absent.jinja}}", "does not exist"),
        ("{overrides: {c/enum.h.jinja: folder}}", "must name a regular file"),
        ("{overrides: {c/enum.h.jinja: ../outside.jinja}}", "relative path inside the module directory"),
        ("{overrides: {c/enum.h.jinja: link.jinja}}", "must resolve inside the module directory"),
        ("{overrides: {c/enum.h.jinja: 3}}", "must be a nonempty string"),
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
    directory = tmp_path / "custom/c"
    directory.mkdir(parents=True)
    (tmp_path / "elsewhere.jinja").write_text("escaped", encoding="utf-8")
    os.symlink(tmp_path / "elsewhere.jinja", directory / "enum.h.jinja")
    compiler = module(tmp_path, "{directory: custom}")

    error = failure(compiler, "c", tmp_path / "out")

    assert error.code == "TEMPLATE_PATH"
    assert not (tmp_path / "out").exists()


@pytest.mark.parametrize(
    ("contents", "code", "message"),
    [
        ("{% if %}", "TEMPLATE_SYNTAX", "c/enum.h.jinja line 2"),
        ("{{ missing_value }}", "TEMPLATE_RENDER", "'missing_value' is undefined"),
        ("{% include 'c/enum.h.jinja' %}", "TEMPLATE_RECURSION", "recursive"),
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

    compiler = module(tmp_path, "{overrides: {c/enum.h.jinja: broken.jinja}}")

    error = failure(compiler, "c", tmp_path / "out")

    assert error.code == code
    assert message in str(error)
    assert not (tmp_path / "out").exists()


def test_a_traversing_include_is_not_found(tmp_path):
    (tmp_path / "custom").mkdir()
    (tmp_path / "custom/header.jinja").write_text(MODEL + "{% include '../demo.idl' %}", encoding="utf-8")
    compiler = module(tmp_path, "{directory: custom, overrides: {c/enum.h.jinja: custom/header.jinja}}")

    assert failure(compiler, "c", tmp_path / "out").code == "TEMPLATE_MISSING"


@pytest.mark.parametrize("contents", ["// No declaration.\n", "{# polyglue render-model 7 #}\n"])
def test_a_custom_template_must_declare_the_render_model_of_its_family(tmp_path, contents):
    (tmp_path / "header.jinja").write_text(contents, encoding="utf-8")
    compiler = module(tmp_path, "{overrides: {c/enum.h.jinja: header.jinja}}")

    error = failure(compiler, "c", tmp_path / "out")

    assert error.code == "TEMPLATE_CONTRACT"
    assert "{# polyglue render-model 1 #}" in str(error) and "the c render-model" in str(error)
    assert not (tmp_path / "out").exists()


def test_every_built_in_template_belongs_to_a_versioned_family():
    assert {template_family(template) for template in builtin_template_ids()} == set(RENDER_MODEL_VERSIONS)


def test_the_template_guide_lists_every_built_in_template_and_family_version():
    guide = (Path(__file__).resolve().parents[1] / "docs/templates.md").read_text(encoding="utf-8")
    listed = set(re.findall(r"^\| `([^`]+\.jinja)` \|", guide, re.MULTILINE))
    families = dict(re.findall(r"^\| `([a-z-]+)` \| .+ \| (\d+) \|$", guide, re.MULTILINE))

    assert listed == builtin_template_ids()
    assert {family: int(version) for family, version in families.items()} == RENDER_MODEL_VERSIONS


def test_a_cycle_through_several_overrides_names_its_chain(tmp_path):
    (tmp_path / "first.jinja").write_text(MODEL + "{% include 'cpp/fields.jinja' %}", encoding="utf-8")
    (tmp_path / "second.jinja").write_text(MODEL + "{% include 'cpp/file.jinja' %}", encoding="utf-8")
    compiler = module(tmp_path, "{overrides: {cpp/file.jinja: first.jinja, cpp/fields.jinja: second.jinja}}")

    error = failure(compiler, "cpp", tmp_path / "out")

    assert error.code == "TEMPLATE_RECURSION"
    assert "cpp/fields.jinja -> cpp/file.jinja -> cpp/fields.jinja" in str(error)
    assert not (tmp_path / "out").exists()


def test_an_override_extends_a_built_in_template(tmp_path):
    (tmp_path / "enum.jinja").write_text(MODEL + "{% extends 'builtin/cpp/enum.hpp.jinja' %}", encoding="utf-8")
    compiler = module(tmp_path, "{overrides: {cpp/enum.hpp.jinja: enum.jinja}}")
    (tmp_path / "plain.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")

    compiler.generate("cpp", tmp_path / "custom")
    Compiler.from_file(tmp_path / "plain.yaml").generate("cpp", tmp_path / "plain")

    assert read_api(tmp_path / "custom", "demo", "cpp") == read_api(tmp_path / "plain", "demo", "cpp")
    templates = recorded(tmp_path / "custom", "cpp")["cpp"]
    assert templates["cpp/enum.hpp.jinja"]["source"] == "enum.jinja"
    assert templates["builtin/cpp/enum.hpp.jinja"]["source"] == "builtin/cpp/enum.hpp.jinja"


def test_an_override_broken_after_a_generation_reports_its_syntax(tmp_path):
    custom = tmp_path / "header.jinja"
    custom.write_text(MODEL + "// Custom header.\n", encoding="utf-8")
    compiler = module(tmp_path, "{overrides: {c/enum.h.jinja: header.jinja}}")
    compiler.generate("c", tmp_path / "out")
    custom.write_text(MODEL + "{% if %}", encoding="utf-8")

    assert failure(compiler, "c", tmp_path / "out").code == "TEMPLATE_SYNTAX"


def test_an_unreadable_directory_template_is_a_template_error(tmp_path, monkeypatch):
    directory = tmp_path / "custom/c"
    directory.mkdir(parents=True)
    (directory / "enum.h.jinja").write_text(MODEL, encoding="utf-8")
    compiler = module(tmp_path, "{directory: custom}")
    read = Path.read_bytes

    def refuse(path: Path) -> bytes:
        if path.name == "enum.h.jinja" and "custom" in path.parts:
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
