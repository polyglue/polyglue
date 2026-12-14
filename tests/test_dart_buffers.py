from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLE = Path(__file__).resolve().parents[1] / "examples/dart/buffers/module.yaml"


def project(path: Path, source: str, settings: str = "{package: demo}") -> Path:
    path.mkdir(exist_ok=True)
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  dart: {settings}\n", encoding="utf-8")
    return config


# Dart lends the owner token of a PolyGlueData for every buffer, the glue opens a scoped lease for each view, and a returned DataRef is adopted without a copy.
def test_dart_lends_buffers_to_native_implementations(tmp_path):
    bundle = tmp_path / "dart"
    Compiler.from_file(EXAMPLE).generate("dart", bundle)
    adapter = (bundle / "dart/lib/src/darkroom_darkroom_adapter.dart").read_text(encoding="utf-8")
    barrel = (bundle / "dart/lib/darkroom.dart").read_text(encoding="utf-8")
    glue = (bundle / "darkroom-dart.cpp").read_text(encoding="utf-8")

    assert "    int checksum(PolyGlueData photo);" in adapter and "    void invert(PolyGlueData photo);" in adapter
    assert "_arg1.encode(input, 0);" in adapter and "PolyGlueData.adopt(output, 0)" in adapter
    assert "export 'package:polyglue_support/polyglue_data.dart';" in barrel
    assert "#include <polyglue/data-lease.hpp>" in glue and "::polyglue::abi::Token argument1{};" in glue
    assert "polyglue::detail::DataLease::read(argument1, [&](::polyglue::abi::BytesView view1) noexcept {" in glue
    assert "polyglue::detail::DataLease::write(argument1, [&](::polyglue::abi::MutableBytesView view1) noexcept {" in glue
    assert "// Dart adopts the returned DataRef and releases it on release or when the collector drops it." in glue

    # A Dart function passed as a callback borrows the view and retains the DataRef it receives, and transfers the DataRef it returns.
    tint = (bundle / "dart/lib/src/darkroom_tint_adapter.dart").read_text(encoding="utf-8")

    assert "final value = provider(PolyGlueData.borrow(input, 0), PolyGlueData.retain(input, 4));" in tint and "value.transfer(output, 0);" in tint
    assert "import 'package:polyglue_support/scalar_values.dart';" not in tint


@pytest.mark.parametrize(
    ("source", "settings", "message"),
    [
        ("interface Editor +cpp { checksum(photo: DataView): uint32; }", "{package: demo, web: true}", "Dart Web buffers, as Editor.checksum passes, are not implemented"),
        ("interface Editor +cpp { async load(): DataRef; }", "{package: demo}", "Dart passes buffers only in synchronous operations, and Editor.load is async"),
        ("interface Editor +cpp { load(): optional<DataRef>; }", "{package: demo}", "Dart passes a DataRef only directly, and Editor.load nests one in another value"),
    ],
)
def test_dart_rejects_buffers_it_cannot_pass(tmp_path, source, settings, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source, settings)).generate("dart", tmp_path / "out")
