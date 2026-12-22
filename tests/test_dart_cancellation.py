from pathlib import Path

from polyglue.compiler import Compiler

EXAMPLE = Path(__file__).resolve().parents[1] / "examples/dart/cancellation/module.yaml"


# Dart passes a CancellationToken from the support package, copying its native token into the call words, and the package exports the source that cancels it.
def test_dart_passes_cancellation_tokens_to_native_implementations(tmp_path):
    bundle = tmp_path / "dart"
    Compiler.from_file(EXAMPLE).generate("dart", bundle)
    adapter = (bundle / "dart/lib/src/clinic_clinic_adapter.dart").read_text(encoding="utf-8")
    barrel = (bundle / "dart/lib/clinic.dart").read_text(encoding="utf-8")

    assert "    String checkup(String name, CancellationToken cancellation);" in adapter
    assert "import 'package:polyglue_support/cancellation.dart';" in adapter
    assert "polyglueArg2.encode(" in adapter
    assert "export 'package:polyglue_support/cancellation.dart';" in barrel


# A Dart implementation retains the token native code lends for one call, so it keeps observing it after the call returns.
def test_dart_implementations_retain_the_tokens_they_receive(tmp_path):
    bundle = tmp_path / "dart"
    Compiler.from_file(EXAMPLE).generate("dart", bundle)
    adapter = (bundle / "dart/lib/src/clinic_nurse_adapter.dart").read_text(encoding="utf-8")

    assert "provider.triage(inputValues.readText(0), CancellationToken.received(input, 1))" in adapter
    assert "import 'package:polyglue_support/scalar_values.dart';" not in adapter
