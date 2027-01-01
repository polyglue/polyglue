import json

from polyglue.cli import main

SHARED = "enum Mood { Calm = 1 } record User { id: int32; } record Page<T> { items: list<T>; } const Limit: int32 = 3; record Spare { id: int32; } interface Base { run(): void; }"


def project(root, source, shared=SHARED):
    (root / "shared").mkdir(parents=True)
    (root / "shared/module.yaml").write_text("module: {name: shared}\nsources: [shared.idl]\ntargets: {cpp: {}}\n", encoding="utf-8")
    (root / "shared/shared.idl").write_text(shared, encoding="utf-8")
    config = root / "module.yaml"
    config.write_text("module: {name: app}\nsources: [app.idl]\ndependencies: {shared: {path: shared/module.yaml}}\ntargets: {cpp: {}}\n", encoding="utf-8")
    (root / "app.idl").write_text(source, encoding="utf-8")
    return config


def test_an_unused_import_warns_in_every_command_and_fails_none(tmp_path, capsys):
    config = project(tmp_path, "import shared.{User, Spare};\nimport shared as common;\ninterface Service { load(): User; }\n")
    lines = [f"{tmp_path / 'app.idl'}:1:1: warning: UNUSED_IMPORT: Import Spare is never used", f"{tmp_path / 'app.idl'}:2:1: warning: UNUSED_IMPORT: Import common is never used"]

    assert main(["support", "--config", str(config)]) == 0
    assert capsys.readouterr().err == ""

    for command in ("analyze-sources", "validate", "generate"):
        assert main([command, "--config", str(config)]) == 0
        output = capsys.readouterr()
        assert output.err.splitlines() == lines and "UNUSED_IMPORT" not in output.out

    assert main(["validate", "--config", str(config), "--json"]) == 0
    output = capsys.readouterr()
    records = [json.loads(line) for line in output.err.splitlines()]
    assert json.loads(output.out) == {"modules": [{"module": "app", "targets": ["cpp"]}]}
    assert [(record["code"], record["severity"], record["module"], record["target"], record["span"]["line"]) for record in records] == [("UNUSED_IMPORT", "warning", "app", None, 1), ("UNUSED_IMPORT", "warning", "app", None, 2)]


def test_warnings_become_errors_before_any_file_is_written(tmp_path, capsys):
    config = project(tmp_path, "import shared.{User, Spare};\ninterface Service { load(): User; }\n")

    assert main(["generate", "--config", str(config), "--warnings-as-errors"]) == 1
    assert capsys.readouterr().err == f"{tmp_path / 'app.idl'}:1:1: UNUSED_IMPORT: Import Spare is never used\n"
    assert not (tmp_path / "generated").exists()

    assert main(["analyze-sources", "--config", str(config), "--warnings-as-errors", "--json"]) == 1
    output = capsys.readouterr()
    assert output.out == "" and json.loads(output.err)["severity"] == "error"

    (tmp_path / "app.idl").write_text("import shared.User;\ninterface Service { load(): User; }\n", encoding="utf-8")
    assert main(["support", "--config", str(config)]) == 0
    assert main(["generate", "--config", str(config), "--warnings-as-errors"]) == 0
    assert capsys.readouterr().err == ""


# An import counts as used wherever a declaration can name it: a base, a type argument, a default value, an enum member, a specialization and a module alias.
def test_every_use_of_an_import_is_found(tmp_path, capsys):
    source = """import shared.{User, Mood, Page, Limit, Base};
import shared as common;
record Visit { mood: Mood = Mood.Calm; count: int32 = Limit; spare: optional<common.Spare> = null; }
interface Service : Base { visit(visits: list<Visit>): void; }
specialize Page<User> as UserPage;
"""
    config = project(tmp_path, source)

    assert main(["analyze-sources", "--config", str(config), "--warnings-as-errors"]) == 0
    assert capsys.readouterr().err == ""


def test_a_dependency_reports_its_warnings_only_when_it_is_selected(tmp_path, capsys):
    config = project(tmp_path, "import shared.User;\ninterface Service { load(): User; }\n")
    other = tmp_path / "other"
    other.mkdir()
    (other / "module.yaml").write_text("module: {name: other}\nsources: [other.idl]\n", encoding="utf-8")
    (other / "other.idl").write_text("record Extra { id: int32; }", encoding="utf-8")
    (tmp_path / "shared/module.yaml").write_text("module: {name: shared}\nsources: [shared.idl]\ntargets: {cpp: {}}\ndependencies: {other: {path: ../other/module.yaml}}\n", encoding="utf-8")
    (tmp_path / "shared/shared.idl").write_text(f"import other.Extra;\n{SHARED}", encoding="utf-8")

    assert main(["support", "--config", str(config)]) == 0
    assert main(["validate", "--config", str(config)]) == 0
    assert capsys.readouterr().err == ""

    assert main(["analyze-sources", "--config", str(tmp_path / "shared/module.yaml")]) == 0
    assert "Import Extra is never used" in capsys.readouterr().err


# A project generates the dependencies it does not list, so their warnings count too.
def test_a_project_reports_the_warnings_of_every_module_it_generates(tmp_path, capsys):
    project(tmp_path, "import shared.User;\ninterface Service { load(): User; }\n")
    (tmp_path / "other").mkdir()
    (tmp_path / "other/module.yaml").write_text("module: {name: other}\nsources: [other.idl]\ntargets: {cpp: {}}\n", encoding="utf-8")
    (tmp_path / "other/other.idl").write_text("record Extra { id: int32; }", encoding="utf-8")
    (tmp_path / "shared/module.yaml").write_text("module: {name: shared}\nsources: [shared.idl]\ntargets: {cpp: {}}\ndependencies: {other: {path: ../other/module.yaml}}\n", encoding="utf-8")
    (tmp_path / "shared/shared.idl").write_text(f"import other.Extra;\n{SHARED}", encoding="utf-8")
    (tmp_path / "polyglue.yaml").write_text("project: {output: out}\nmodules: [module.yaml]\n", encoding="utf-8")

    assert main(["validate", "--config", str(tmp_path / "polyglue.yaml"), "--warnings-as-errors"]) == 1
    assert "Import Extra is never used" in capsys.readouterr().err
