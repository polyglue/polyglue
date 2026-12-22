import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


# A generated Dart bundle imports its runtime as package:polyglue_support, so a check must run inside a package that resolves it.
def test_dart_checks_import_generated_bundles_through_their_package():
    sources = sorted(path for path in (ROOT / "examples").rglob("*.dart") if ".dart_tool" not in path.parts)
    relative = [path.relative_to(ROOT).as_posix() for path in sources if re.search(r"""^import ['"](\.\./)+bundle/""", path.read_text(encoding="utf-8"), re.MULTILINE)]

    assert sources
    assert relative == []


def test_dart_workflow_runs_every_check_from_a_resolved_package():
    workflow = (ROOT / ".github/workflows/dart.yml").read_text(encoding="utf-8")
    runs = re.findall(r"""^\s*(?:"\$\{watch\[@\]\}" )?dart run (\S+)""", workflow, re.MULTILINE)

    assert runs
    assert [script for script in runs if not script.startswith("bin/")] == []
