from pathlib import Path

import yaml

from polyglue.cli import main

DOMAIN = "record User { id: uint64; } interface Clock +cpp +swift { now(): int64; }"
REPOSITORY = "import domain.{User, Clock}; interface Users +cpp { static create(clock: Clock): Users; find(id: uint64): User; }"


def project(root: Path, settings: str, targets: str, *, domain: str = DOMAIN, repository_targets: str | None = None) -> Path:
    for name, idl, dependencies, own in (("domain", domain, "", targets), ("repository", REPOSITORY, "dependencies: {domain: {path: ../domain/module.yaml}}\n", repository_targets or targets)):
        (root / name).mkdir(parents=True)
        (root / name / f"{name}.idl").write_text(idl, encoding="utf-8")
        (root / name / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [{name}.idl]\n{dependencies}targets: {own.replace('NAME', name)}\n", encoding="utf-8")

    (root / "polyglue.yaml").write_text(f"project: {settings}\nmodules: [repository/module.yaml]\n", encoding="utf-8")
    return root / "polyglue.yaml"


def generate(config: Path, *options: str) -> int:
    assert main(["support", "--config", str(config)]) == 0
    return main(["generate", "--config", str(config), *options])


def test_a_project_gathers_the_code_of_its_modules_below_one_folder(tmp_path):
    config = project(tmp_path, "{output: build/bindings}", "{dart: {}, cpp: {}, csharp: {output: own}}")
    assert generate(config) == 0

    # The packages find each other through relative paths, and an output of the module YAML stays beside the module.
    package = tmp_path / "build/bindings/repository/dart"
    pubspec = yaml.safe_load((package / "pubspec.yaml").read_text(encoding="utf-8"))
    assert (package / pubspec["dependencies"]["domain"]["path"] / "pubspec.yaml").resolve() == tmp_path / "build/bindings/domain/dart/pubspec.yaml"
    assert (package / pubspec["dependencies"]["polyglue_support"]["path"] / "pubspec.yaml").resolve() == tmp_path / "build/bindings/support/dart/pubspec.yaml"
    assert (tmp_path / "domain/own/csharp/User.cs").is_file() and (tmp_path / "domain/own/cpp/domain/User.hpp").is_file()
    assert not (tmp_path / "domain/generated").exists()


def test_moving_the_code_of_a_project_updates_a_module_that_stays(tmp_path):
    config = project(tmp_path, "{output: first}", "{dart: {}}", repository_targets="{dart: {output: here}}")
    assert generate(config) == 0

    config.write_text(config.read_text(encoding="utf-8").replace("first", "second"), encoding="utf-8")
    assert generate(config) == 0
    pubspec = (tmp_path / "repository/here/dart/pubspec.yaml").read_text(encoding="utf-8")
    assert "../../../second/domain/dart" in pubspec and "../../../second/support/dart" in pubspec
    assert not (tmp_path / "first/domain").exists()


# JavaScript names the support by its path, so moving the folder changes the generated code.
def test_moving_the_support_updates_the_code_that_names_it(tmp_path):
    config = project(tmp_path, "{support: support}", "{wasm: {}}")
    assert generate(config) == 0
    script = tmp_path / "domain/generated/js/domain.mjs"
    assert 'from "../../../support/wasm/module.mjs"' in script.read_text(encoding="utf-8")

    config.write_text(config.read_text(encoding="utf-8").replace("support: support", "support: vendor/support"), encoding="utf-8")
    assert generate(config) == 0
    assert 'from "../../../vendor/support/wasm/module.mjs"' in script.read_text(encoding="utf-8")


def test_an_output_outside_the_project_folder_is_refused(tmp_path, capsys):
    assert main(["validate", "--config", str(project(tmp_path, "{output: ../out}", "{c: {}}"))]) == 1
    error = capsys.readouterr().err
    assert "CONFIG_PATH" in error and "project.output must be a relative path" in error


def test_the_effective_configuration_shows_the_shared_folder(tmp_path, capsys):
    assert main(["config", "--config", str(project(tmp_path, "{output: out}", "{swift: {}, c: {}}"))]) == 0
    output = capsys.readouterr().out
    assert 'domain: targets.swift.output = "out/domain" (default)' in output and 'domain: targets.c.output = "out/domain" (default)' in output
