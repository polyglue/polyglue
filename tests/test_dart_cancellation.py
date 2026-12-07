from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLE = Path(__file__).resolve().parents[1] / "examples/dart/cancellation/module.yaml"


def project(path: Path, source: str, settings: str = "{package: demo}") -> Path:
    path.mkdir(exist_ok=True)
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  dart: {settings}\n", encoding="utf-8")
    return config


# Dart passes a CancellationToken from the support package, copying its native token into the call words, and the package exports the source that cancels it.
def test_dart_passes_cancellation_tokens_to_native_implementations(tmp_path):
    bundle = tmp_path / "dart"
    Compiler.from_file(EXAMPLE).generate("dart", bundle)
    adapter = (bundle / "dart/lib/src/clinic_clinic_adapter.dart").read_text(encoding="utf-8")
    barrel = (bundle / "dart/lib/clinic.dart").read_text(encoding="utf-8")

    assert "    String checkup(String name, CancellationToken cancellation);" in adapter
    assert "import 'package:polyglue_support/cancellation.dart';" in adapter
    assert "_arg2.encode(" in adapter
    assert "export 'package:polyglue_support/cancellation.dart';" in barrel


@pytest.mark.parametrize(
    ("source", "settings", "message"),
    [
        ("interface Clinic +cpp { checkup(cancellation: CancellationToken): void; }", "{package: demo, web: true}", "Dart Web cancellation tokens, as Clinic.checkup takes, are not implemented"),
        ("interface Clinic +cpp +dart { checkup(cancellation: CancellationToken): void; }", "{package: demo}", "Dart cannot implement Clinic.checkup, because receiving a CancellationToken in Dart is not implemented"),
    ],
)
def test_dart_rejects_tokens_it_cannot_pass(tmp_path, source, settings, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source, settings)).generate("dart", tmp_path / "out")
