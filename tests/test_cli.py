import json
from importlib.metadata import version

import pytest

from polyglue.cli import main


def test_cli_version_uses_installed_package_metadata(capsys):
    with pytest.raises(SystemExit) as raised:
        main(["--version"])

    assert raised.value.code == 0
    assert capsys.readouterr().out.strip() == f"polyglue {version('polyglue')}"


def test_cli_analyzes_sources_and_reports_json_without_writing_output(tmp_path, monkeypatch, capsys):
    monkeypatch.chdir(tmp_path)
    config = tmp_path / "polyglue.yaml"
    config.write_text("modules: [module.yaml]", encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: example}\nsources: [example.idl]", encoding="utf-8")
    source = tmp_path / "example.idl"
    source.write_text("module example; record User { id: uint64; }", encoding="utf-8")
    before = set(tmp_path.iterdir())

    assert main(["analyze-sources"]) == 0
    assert capsys.readouterr().out == "Analyzed 1 source files and 1 declarations.\n"
    assert main(["analyze-sources", "--json"]) == 0
    assert json.loads(capsys.readouterr().out) == {"source_files": 1, "declarations": 1}
    assert set(tmp_path.iterdir()) == before


def test_cli_reports_related_locations_on_stderr(tmp_path, capsys):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: example}\nsources: [example.idl]", encoding="utf-8")
    source = tmp_path / "example.idl"
    source.write_text("module example;\nrecord User {}\nrecord User {}\n", encoding="utf-8")

    assert main(["analyze-sources", "--config", str(config)]) == 1
    output = capsys.readouterr()
    assert not output.out
    assert f"{source}:3:1: DUPLICATE_SYMBOL:" in output.err
    assert f"{source}:2:1: related location" in output.err

    assert main(["analyze-sources", "--config", str(config), "--json"]) == 1
    diagnostic = json.loads(capsys.readouterr().err)
    assert diagnostic["code"] == "DUPLICATE_SYMBOL"
    assert diagnostic["span"]["line"] == 3
    assert [span["line"] for span in diagnostic["related"]] == [2]
