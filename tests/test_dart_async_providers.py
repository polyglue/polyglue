from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLES = Path(__file__).resolve().parents[1] / "examples"


def project(path: Path, source: str) -> Path:
    path.mkdir()
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    return config


def test_dart_async_providers_queue_native_operations_for_the_isolate_event_loop(tmp_path):
    Compiler.from_file(EXAMPLES / "courier/module.yaml").generate("dart", tmp_path / "dart")
    src = tmp_path / "dart/dart/lib/src"
    adapter = (src / "polyglue_courier_interface_fetcher_adapter.dart").read_text(encoding="utf-8")
    library = (src / "native_bindings.dart").read_text(encoding="utf-8")
    bridge = (tmp_path / "dart/polyglue-dart.cpp").read_text(encoding="utf-8")
    dispatch = adapter[adapter.index("DartDispatch dispatchFetcher") : adapter.index("DartStart startFetcher")]
    start = adapter[adapter.index("DartStart startFetcher") : adapter.index("Fetcher makeFetcherProxy")]

    assert "case 3:\n                final value = provider.count();" in dispatch
    assert "case 0:" not in dispatch
    assert "return (operation, input, inputValues, output, outputValues) async {" in start
    assert "case 0:\n                final value = await provider.fetch(inputValues.readText(0));\n                writeParcel(value, output, 0, outputValues, PolyGlueStatus.invalidDescriptor);" in start
    assert "case 2:\n                await provider.rest();\n                return;" in start
    assert "case 3:" not in start
    assert "_bridge.setService('polyglue_dart_service_set_polyglue_courier_interface_fetcher', dispatchFetcher(provider), startFetcher(provider));" in library
    assert "auto job = polyglue_dart::Job::create(0, completion, execution, 1, true, 2, true, finishPolyglueCourierCallFetcherFetch);" in bridge
    assert "return static_cast<const polyglue_dart::Provider*>(cookie)->enqueue(std::move(job));" in bridge
    assert "return polyglue_courier_async_fetcher_fetch_fail(job.completion(), polyglue_dart::Job::terminal(status));" in bridge
    assert "const auto completed = polyglue_courier_async_fetcher_fetch_complete(job.completion(), value);" in bridge
    assert "return polyglue_courier_async_fetcher_rest_complete(job.completion());" in bridge
    assert "polyglue_dart_service_set_polyglue_courier_interface_fetcher" in bridge
    assert "polyglue_dart_bind_polyglue_courier_interface_fetcher" not in bridge


def test_dart_async_providers_release_transferred_results_and_mark_tagged_results(tmp_path):
    source = "interface Ticket +cpp { number(): int32; } interface Office +dart { async open(): Ticket; async check(): Result<int32, string>; async find(): optional<int32>; }"
    Compiler.from_file(project(tmp_path / "project", source)).generate("dart", tmp_path / "dart")
    adapter = (tmp_path / "dart/dart/lib/src/polyglue_demo_interface_office_adapter.dart").read_text(encoding="utf-8")
    bridge = (tmp_path / "dart/polyglue-dart.cpp").read_text(encoding="utf-8")

    assert "final polyglueExchange = PolyGlueExchange.implementation(DartBridge.current);\n                final value = await provider.open();\n                polyglueWriteTicket(polyglueExchange, value, output, 0);" in adapter
    assert "const auto released = polyglue_provider_release(value);\n        return completed != POLYGLUE_OK ? completed : released;" in bridge
    assert bridge.count("job->output()[0] = 2;") == 2


def test_dart_callbacks_are_functions_lent_to_native_code_and_closed_after_a_dart_implementation_returns(tmp_path):
    Compiler.from_file(EXAMPLES / "courier/module.yaml").generate("dart", tmp_path / "dart")
    src = tmp_path / "dart/dart/lib/src"
    declaration = (src / "polyglue_courier_callback_progress.dart").read_text(encoding="utf-8")
    callback = (src / "polyglue_courier_callback_progress_adapter.dart").read_text(encoding="utf-8")
    sorter = (src / "polyglue_courier_interface_sorter_adapter.dart").read_text(encoding="utf-8")
    library = (src / "native_bindings.dart").read_text(encoding="utf-8")
    bridge = (tmp_path / "dart/polyglue-dart.cpp").read_text(encoding="utf-8")

    assert "typedef Progress = bool Function(int done, int total);" in declaration
    assert "final value = provider(decodeInt(input[0], 32, true), decodeInt(input[1], 32, true));" in callback
    assert "final owner = exchange.bridge.bindProvider('polyglue_dart_bind_polyglue_courier_callback_progress', dispatchProgress(value));\n    exchange.lent.add(owner);" in callback
    assert "final owner = bridge.borrowOwner(words + offset);\n    exchange.lent.add(owner);\n    return (int _arg1, int _arg2) {" in callback
    assert "final value = polyglueExchange.closeAfter(() => provider.sort(decodeInt(input[0], 32, true), polyglueReadProgress(polyglueExchange, input, 1)));" in sorter
    assert "    @override\n    int sort(int _arg1, Progress _arg2) {" in sorter
    assert "Progress" not in library
    assert "polyglue_dart_bind_polyglue_courier_callback_progress" in bridge
    assert "polyglue_dart_service_get_polyglue_courier_callback_progress" not in bridge


def test_dart_implementations_receive_only_scoped_callbacks(tmp_path):
    source = 'callback Done(value: int32): void; interface Worker +dart { keep(@ownership("retained") done: Done): void; }'

    with pytest.raises(SemanticError, match="A Dart implementation receives only scoped callbacks"):
        Compiler.from_file(project(tmp_path / "project", source)).generate("dart", tmp_path / "dart")
