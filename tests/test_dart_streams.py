from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLE = Path(__file__).resolve().parents[1] / "examples/dart/streams/module.yaml"


def project(path: Path, source: str, settings: str = "{package: demo}") -> Path:
    path.mkdir(exist_ok=True)
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  dart: {settings}\n", encoding="utf-8")
    return config


# Dart listens to a stream a synchronous operation returns: the glue takes each event and hands Dart a copy of its item, and the adapter wraps the source in a Dart Stream.
def test_dart_listens_to_streams_that_native_operations_return(tmp_path):
    bundle = tmp_path / "dart"
    Compiler.from_file(EXAMPLE).generate("dart", bundle)
    glue = (bundle / "kennel-dart.cpp").read_text(encoding="utf-8")
    adapter = (bundle / "dart/lib/src/kennel_kennel_adapter.dart").read_text(encoding="utf-8")

    assert 'extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_take_kennel_stream_walk(const polyglue_token* subscription, std::uint32_t* event, polyglue::dart::Materialize decode) {' in glue
    assert "const std::unique_ptr<kennel_stream_walk_event, decltype(&kennel_stream_walk_event_clear)> owned(&taken, kennel_stream_walk_event_clear);" in glue
    assert "// Dart owns the returned stream source from here, and listening to the stream consumes it." in glue
    assert "_bridge.readStream(output, 'polyglue_dart_take_kennel_stream_walk', (item, itemValues) => readWalk(item, 0, itemValues))" in adapter
    assert "import 'kennel_walk.dart';" in adapter
    assert "    Stream<Walk> walks(int count);" in adapter


@pytest.mark.parametrize(
    ("source", "settings", "message"),
    [
        ("interface Sensor +cpp { readings(): Stream<int32>; }", "{package: demo, web: true}", "Dart Web streams, as Sensor.readings returns, are not implemented"),
        ("interface Sensor +cpp { async readings(): Stream<int32>; }", "{package: demo}", "Dart listens to streams that Sensor.readings returns only from a synchronous operation"),
        ("interface Sensor +cpp +dart { readings(): Stream<int32>; }", "{package: demo}", "Dart cannot implement Sensor.readings, because producing a stream from Dart is not implemented"),
        ("interface Peer +cpp { id(): int32; } interface Sensor +cpp { readings(): Stream<Peer>; }", "{package: demo}", "Dart streams of interface references or buffers, as Sensor.readings returns, are not implemented"),
    ],
)
def test_dart_rejects_streams_it_cannot_listen_to(tmp_path, source, settings, message):
    config = project(tmp_path, source, settings)

    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(config).generate("dart", tmp_path / "out")
