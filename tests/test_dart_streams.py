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
    # An async operation's stream reaches Dart through the same reader, and the native delivery hands Dart its source.
    trainer = (bundle / "dart/lib/src/kennel_trainer_adapter.dart").read_text(encoding="utf-8")
    assert "}, (output, outputValues) => _bridge.readStream(output, 'polyglue_dart_take_kennel_stream_tag', (item, itemValues) => polyglueReadTag(PolyGlueExchange.caller(_bridge), item, 0)));" in trainer
    assert "    Future<Stream<Tag>> badges(int count);" in trainer


# A Dart implementation's stream feeds a new native stream through the bridge, and the glue offers each item it reads from the words Dart wrote.
def test_dart_implementations_produce_streams(tmp_path):
    bundle = tmp_path / "dart"
    Compiler.from_file(EXAMPLE).generate("dart", bundle)
    glue = (bundle / "kennel-dart.cpp").read_text(encoding="utf-8")
    adapter = (bundle / "dart/lib/src/kennel_walker_adapter.dart").read_text(encoding="utf-8")

    assert 'extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_offer_kennel_stream_walk(const polyglue_token* producer, const std::uint64_t* item, const polyglue::detail::ByteValues* inputValues) {' in glue
    assert "return kennel_stream_walk_offer(*producer, value);" in glue
    assert "polyglueModuleBridge.writeStream(value, output + 0, 'polyglue_dart_offer_kennel_stream_walk', 5, true, (item, itemWords, itemValues) { writeWalk(item, itemWords, 0, itemValues, PolyGlueStatus.invalidDescriptor); return null; })" in adapter
    # A reference item is lent through its own exchange, which the feed closes after native code has copied the item.
    assert "(item, itemWords, itemValues) { final polyglueExchange = PolyGlueExchange.caller(polyglueModuleBridge); try { polyglueWriteTag(polyglueExchange, item, itemWords, 0); } catch (_) { polyglueExchange.close(); rethrow; } return polyglueExchange.close; })" in adapter
    assert "import 'service_registry.dart';" in adapter
    # An async Dart implementation hands the stream it resolves to the same writer, and completing the operation takes the source.
    pacer = (bundle / "dart/lib/src/kennel_pacer_adapter.dart").read_text(encoding="utf-8")
    assert "final value = await provider.laps(decodeInt(input[0], 32, true));\n                polyglueModuleBridge.writeStream(value, output + 0, 'polyglue_dart_offer_kennel_stream_int64', 1, false," in pacer


WEB_STREAM = ("interface Sensor +cpp { readings(): Stream<int32>; }", "{package: demo, web: true}", "Dart Web streams, as Sensor.readings returns, are not implemented")
WEB_ASYNC_STATIC = ("interface Sensor +cpp { static async calibrate(): int32; }", "{package: demo, web: true}", "Dart Web async static operations, as Sensor.calibrate declares, are not implemented")


@pytest.mark.parametrize(("source", "settings", "message"), [WEB_STREAM, WEB_ASYNC_STATIC])
def test_dart_rejects_web_operations_it_cannot_call(tmp_path, source, settings, message):
    config = project(tmp_path, source, settings)

    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(config).generate("dart", tmp_path / "out")
