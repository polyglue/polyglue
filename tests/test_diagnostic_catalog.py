import ast
import json
import re
from pathlib import Path

import pytest

from polyglue.cli import main
from polyglue.diagnostic_catalog import CATALOG, DIAGNOSTICS, diagnostic
from polyglue.diagnostic_severity import DiagnosticSeverity
from polyglue.semantic_error import SemanticError
from polyglue.source_config import analyze_source_config
from polyglue.source_span import SourceSpan

ROOT = Path(__file__).resolve().parents[1]
RAISING_CALLS = {"SemanticError", "SourceWarning", "output_error", "config_error", "error"}


def raised_codes() -> set[str]:
    codes: set[str] = set()

    for path in sorted((ROOT / "src/polyglue").glob("*.py")):
        for node in ast.walk(ast.parse(path.read_text(encoding="utf-8"))):
            if not isinstance(node, ast.Call):
                continue

            name = node.func.id if isinstance(node.func, ast.Name) else getattr(node.func, "attr", "")
            arguments = node.args[1:] if name == "config_error" else node.args

            if name in RAISING_CALLS and arguments and isinstance(arguments[0], ast.Constant) and isinstance(arguments[0].value, str):
                codes.add(arguments[0].value)

    return codes


def test_every_code_raised_in_the_generator_is_registered():
    codes = raised_codes()

    assert "IDL_SYNTAX" in codes and "CONFIG_UNKNOWN_KEY" in codes and "OUTPUT_UNOWNED" in codes
    assert codes - set(CATALOG) == set()


def test_catalog_codes_are_unique_sorted_and_carry_guidance():
    codes = [entry.code for entry in DIAGNOSTICS]

    assert codes == sorted(set(codes))
    assert all(re.fullmatch(r"[A-Z][A-Z0-9_]+", code) for code in codes)
    assert [entry.code for entry in DIAGNOSTICS if entry.severity is DiagnosticSeverity.WARNING] == ["UNUSED_IMPORT"]
    assert all(entry.summary and entry.guidance.endswith(".") for entry in DIAGNOSTICS)


def test_diagnostics_guide_lists_every_code_with_its_text():
    text = (ROOT / "docs/diagnostics.md").read_text(encoding="utf-8")
    rows = re.findall(r"^\| `([A-Z0-9_]+)` \| (\w+) \| (.+?)\. \| (.+?) \|$", text, re.MULTILINE)

    assert rows == [(entry.code, entry.severity.value, entry.summary, entry.guidance) for entry in DIAGNOSTICS]


def test_an_unregistered_code_cannot_be_raised():
    span = SourceSpan("main.idl", 1, 1, 1, 1, 0, 0)

    with pytest.raises(LookupError, match="NOT_A_CODE is not registered"):
        SemanticError("NOT_A_CODE", "message", span)

    assert SemanticError("IDL_SYNTAX", "message", span).diagnostic == diagnostic("IDL_SYNTAX")


@pytest.mark.parametrize(
    ("text", "code"),
    [
        ("module: {name: sample}\ntargets: {unknown: {}}", "CONFIG_UNKNOWN_KEY"),
        ("module: {name: sample}\ntargets: {kotlin: {package: ''}}", "CONFIG_TYPE"),
        ("module: {name: sample}\ntargets: {cpp: {namespace: 'a::'}}", "CONFIG_VALUE"),
        ("module: {name: sample}\ntargets: {wasm: {output: ../out}}", "CONFIG_PATH"),
        ("module: {name: sample, name: other}", "CONFIG_DUPLICATE_KEY"),
        ("module: {name: sample}\nflag: yes", "CONFIG_SYNTAX"),
    ],
)
def test_configuration_problems_have_specific_codes(tmp_path, text, code):
    config = tmp_path / "module.yaml"
    config.write_text(text, encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        analyze_source_config(config)

    assert raised.value.code == code


def test_json_diagnostics_carry_severity_guidance_module_and_target(tmp_path, capsys):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: sample}\nsources: [main.idl]\ntargets: {cpp: {}}\n", encoding="utf-8")
    (tmp_path / "main.idl").write_text("record Box { value: Missing; }\n", encoding="utf-8")

    assert main(["validate", "--config", str(config), "--json"]) == 1

    diagnostic_text = capsys.readouterr().err.strip()
    document = json.loads(diagnostic_text)

    assert list(document) == sorted(document)
    assert (document["code"], document["severity"], document["guidance"]) == ("UNKNOWN_SYMBOL", "error", CATALOG["UNKNOWN_SYMBOL"].guidance)
    assert (document["module"], document["target"]) == (None, None)

    # A failure of one target names the module and the target.
    (tmp_path / "main.idl").write_text("record Box { tags: set<string> = []; }\n", encoding="utf-8")

    assert main(["validate", "--config", str(config), "--json"]) == 1

    document = json.loads(capsys.readouterr().err.strip())

    assert (document["code"], document["module"], document["target"]) == ("NATIVE_UNSUPPORTED", "sample", "cpp")

    # The files of a run change together, so a failure to write them belongs to no single target and names the file.
    (tmp_path / "main.idl").write_text("record Box { value: int32; }\ninterface Store { put(box: Box): void; }\n", encoding="utf-8")
    owned = tmp_path / "out/cpp/sample/Box.hpp"
    owned.parent.mkdir(parents=True)
    owned.write_text("mine\n", encoding="utf-8")

    assert main(["support", "--config", str(config)]) == 0

    capsys.readouterr()

    assert main(["generate", "--config", str(config), "--output", str(tmp_path / "out"), "--json"]) == 1

    document = json.loads(capsys.readouterr().err.strip())

    assert (document["code"], document["module"], document["target"]) == ("OUTPUT_UNOWNED", None, None)
    assert str(owned) in document["message"] + document["span"]["source_name"]
    assert owned.read_text(encoding="utf-8") == "mine\n"
