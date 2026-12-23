from pathlib import Path

from polyglue.compiler import Compiler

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
    adapter = (src / "courier_warehouse_adapter.dart").read_text(encoding="utf-8")
    library = (src / "service_registry.dart").read_text(encoding="utf-8")
    bridge = (tmp_path / "dart/courier-dart.cpp").read_text(encoding="utf-8")
    dispatch = adapter[adapter.index("DartDispatch dispatchWarehouse") : adapter.index("DartStart startWarehouse")]
    start = adapter[adapter.index("DartStart startWarehouse") : adapter.index("Warehouse makeWarehouseProxy")]

    assert "case 3:\n                final value = provider.count();" in dispatch
    assert "case 0:" not in dispatch
    assert "return (operation, input, inputValues, output, outputValues) async {" in start
    assert "case 0:\n                final value = await provider.fetch(inputValues.readText(0));\n                writeParcel(value, output, 0, outputValues, PolyGlueStatus.invalidDescriptor);" in start
    assert "case 2:\n                await provider.rest();\n                return;" in start
    assert "case 3:" not in start
    assert "polyglueStoreWarehouse(implementation as Warehouse);" in library
    assert "return bridge.bindProvider('polyglue_dart_bind_courier_warehouse', value, dispatchWarehouse(value), startWarehouse(value));" in adapter
    assert "auto job = polyglue::dart::Job::create(0, completion, execution, 1, true, 2, true, finishCourierWarehouseFetch);" in bridge
    assert "return static_cast<const polyglue::dart::Provider*>(cookie)->enqueue(std::move(job));" in bridge
    # The caller receives the details Dart reported, under the operation's own name.
    assert 'auto* failure = job.takeFailure(terminal, "courier.Warehouse.fetch");' in bridge
    assert "return failure != nullptr ? courier_warehouse_fetch_fail_details(job.completion(), failure) : courier_warehouse_fetch_fail(job.completion(), terminal);" in bridge
    assert "return courier_warehouse_fetch_complete(job.completion(), value);" in bridge
    assert "return courier_warehouse_rest_complete(job.completion());" in bridge
    assert "polyglue_dart_bind_courier_warehouse" in bridge


def test_dart_async_providers_complete_by_adopting_transferred_results_and_mark_tagged_results(tmp_path):
    source = "interface Ticket +cpp { number(): int32; } interface Office +dart { async open(): Ticket; async check(): Result<int32, string>; async find(): optional<int32>; }"
    Compiler.from_file(project(tmp_path / "project", source)).generate("dart", tmp_path / "dart")
    adapter = (tmp_path / "dart/dart/lib/src/demo_office_adapter.dart").read_text(encoding="utf-8")
    bridge = (tmp_path / "dart/demo-dart.cpp").read_text(encoding="utf-8")

    assert "final polyglueExchange = PolyGlueExchange.implementation(polyglueModuleBridge);\n                final value = await provider.open();\n                polyglueExchange.deliver(() {\n                    polyglueWriteTicket(polyglueExchange, value, output, 0);\n                });" in adapter
    assert "return polyglue_private_demo_office_open_complete_owned(job.completion(), value);" in bridge and "polyglue_provider_release(value, nullptr)" not in bridge.split("static void discard")[0]
    assert bridge.count("job->output()[0] = 2;") == 2


# A borrowed callback owns a copy of its token, which only closing the exchange frees.
def test_dart_implementations_end_the_callbacks_lent_to_an_async_operation_or_another_callback(tmp_path):
    source = 'callback Signal(step: int32): void; callback Relay(signal: Signal): void; interface Crew +dart { async answer(@ownership("one-shot") signal: Signal): void; }'
    Compiler.from_file(project(tmp_path / "project", source)).generate("dart", tmp_path / "dart")
    src = tmp_path / "dart/dart/lib/src"
    crew = (src / "demo_crew_adapter.dart").read_text(encoding="utf-8")
    relay = (src / "demo_relay_adapter.dart").read_text(encoding="utf-8")

    assert "try {\n                    await provider.answer(polyglueReadSignal(polyglueExchange, input, 0, false));\n                } finally {\n                    polyglueExchange.close();\n                }" in crew
    assert "polyglueExchange.closeAfter(() => provider(polyglueReadSignal(polyglueExchange, input, 0, false)));" in relay


def test_dart_callbacks_are_functions_lent_to_native_code_and_closed_after_a_dart_implementation_returns(tmp_path):
    Compiler.from_file(EXAMPLES / "courier/module.yaml").generate("dart", tmp_path / "dart")
    src = tmp_path / "dart/dart/lib/src"
    declaration = (src / "courier_progress.dart").read_text(encoding="utf-8")
    callback = (src / "courier_progress_adapter.dart").read_text(encoding="utf-8")
    sorter = (src / "courier_sorter_adapter.dart").read_text(encoding="utf-8")
    library = (src / "service_registry.dart").read_text(encoding="utf-8")
    bridge = (tmp_path / "dart/courier-dart.cpp").read_text(encoding="utf-8")

    assert "typedef Progress = bool Function(int done, int total);" in declaration
    assert "final value = provider(decodeInt(input[0], 32, true), decodeInt(input[1], 32, true));" in callback
    assert "final owner = exchange.bridge.bindProvider('polyglue_dart_bind_courier_progress', value, dispatchProgress(exchange.bridge, value));\n    exchange.lent.add(owner);" in callback
    assert "final owner = bridge.borrowOwner(words + offset);\n    exchange.lent.add(owner);\n    return _polyglueCallProgress(bridge, owner);" in callback
    assert "final value = polyglueExchange.closeAfter(() => provider.sort(decodeInt(input[0], 32, true), polyglueReadProgress(polyglueExchange, input, 1, false)));" in sorter
    assert "    @override\n    int sort(int polyglueArg1, Progress polyglueArg2) {" in sorter
    assert "Progress" not in library
    assert "polyglue_dart_bind_courier_progress" in bridge
    assert "polyglue_dart_service_get_courier_progress" not in bridge


# A Dart implementation retains a retained callback, so the function works after the call, and borrows a one-shot lease for the call like a scoped one.
def test_dart_implementations_retain_only_retained_callbacks(tmp_path):
    source = 'callback Done(value: int32): void; interface Worker +dart { keep(@ownership("retained") done: Done): void; once(@ownership("one-shot") done: Done): void; }'
    Compiler.from_file(project(tmp_path / "project", source)).generate("dart", tmp_path / "dart")
    worker = (tmp_path / "dart/dart/lib/src/demo_worker_adapter.dart").read_text(encoding="utf-8")

    assert "provider.keep(polyglueReadDone(polyglueExchange, input, 0, true))" in worker
    assert "provider.once(polyglueReadDone(polyglueExchange, input, 0, false))" in worker


# A call-only interface with async operations still crosses as a reference, so its reader and writer take the per-call exchange and its adapter imports it.
def test_dart_call_only_async_adapters_import_the_exchange(tmp_path):
    source = "record Parcel { name: string; } interface Courier +js +cpp { async deliver(parcel: Parcel): string; } interface PostOffice +cpp { dispatch(courier: Courier, parcel: Parcel): void; }"
    Compiler.from_file(project(tmp_path / "input", source)).generate("dart", tmp_path / "dart")
    adapter = (tmp_path / "dart/dart/lib/src/demo_courier_adapter.dart").read_text(encoding="utf-8")

    assert "import 'package:polyglue_support/polyglue_exchange.dart';" in adapter
    assert "void polyglueWriteCourier(PolyGlueExchange exchange, Courier value, Pointer<Uint64> words, int offset) {" in adapter
