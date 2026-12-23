from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def generate(tmp_path: Path, source: str) -> Path:
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module:\n  name: demo\nsources: [demo.idl]\ntargets:\n  objc: {}\n", encoding="utf-8")
    output = tmp_path / "out"
    Compiler.from_file(tmp_path / "module.yaml").generate("objc", output)
    return output / "objc"


def modules(tmp_path: Path, pantry_module: str, include_prefix: bool = True) -> Path:
    pantry = tmp_path / "pantry"
    kitchen = tmp_path / "kitchen"
    pantry.mkdir()
    kitchen.mkdir()
    (pantry / "pantry.idl").write_text("record Item { name: string; } enum Measure { Gram = 1 } interface Scale { weigh(item: Item): int32; }", encoding="utf-8")
    prefix = "    include_prefix: app/pantry\n" if include_prefix else ""
    (pantry / "module.yaml").write_text(f"module:\n  name: pantry\nsources: [pantry.idl]\ntargets:\n  objc:\n    module: {pantry_module}\n    prefix: Pantry\n{prefix}", encoding="utf-8")
    (kitchen / "kitchen.idl").write_text("import pantry.{Item, Measure, Scale};\nrecord Portion { item: Item; measure: Measure = Measure.Gram; extras: list<Item>; }\ninterface Kitchen +cpp { static create(): Kitchen; weigh(scale: Scale, portion: Portion): Item; }", encoding="utf-8")
    (kitchen / "module.yaml").write_text("module:\n  name: kitchen\nsources: [kitchen.idl]\ndependencies:\n  pantry: {path: ../pantry/module.yaml}\ntargets:\n  objc:\n    module: KitchenKit\n    prefix: Kitchen\n", encoding="utf-8")
    output = tmp_path / "out"
    Compiler.from_file(kitchen / "module.yaml").generate("objc", output)
    return output / "objc"


def test_async_operations_take_completion_blocks_that_swift_imports_as_async(tmp_path):
    source = "record Job { name: string; }\ninterface Handle +cpp { label(): string; }\ninterface Tasks +cpp { async count(job: Job): int32; async echo(job: Job): Job; async reset(): void; async find(name: string): optional<string>; async open(name: string): Handle; async flag(on: bool): bool; }\ninterface Worker +cpp +objc { async run(job: Job): int32; async reset(): void; async find(name: string): optional<string>; async open(name: string): Handle; }"
    objc = generate(tmp_path, source)
    tasks = (objc / "demo-tasks.h").read_text(encoding="utf-8")
    tasks_source = (objc / "demo-tasks.mm").read_text(encoding="utf-8")
    worker = (objc / "demo-worker.mm").read_text(encoding="utf-8")

    assert "- (void)count:(DemoJob *)job completion:(NS_SWIFT_SENDABLE void (^)(int32_t result, NSError * _Nullable error))completion NS_SWIFT_NAME(count(_:completion:)) NS_SWIFT_ASYNC_NAME(count(_:));" in tasks
    assert "- (void)resetWithCompletion:(NS_SWIFT_SENDABLE void (^)(NSError * _Nullable error))completion NS_SWIFT_NAME(reset(completion:)) NS_SWIFT_ASYNC_NAME(reset());" in tasks
    assert "void (^)(NSString * _Nullable_result result, NSError * _Nullable error)" in tasks
    assert "void (^)(DemoHandle * _Nullable result, NSError * _Nullable error)" in tasks
    assert "using CompletionDemoTasksCount = void (^)(int32_t result, NSError * _Nullable error);" in tasks_source
    assert "demo_tasks_count_start_completion_tracked(context, owner, polyglue::ObjcConversion<demo_job>::fromObjc(arg1, capture), deliverDemoTasksCount, user, operation);" in tasks_source
    assert "value = polyglue::ObjcInterface<demo_handle_table>::adopt(*result);" in tasks_source
    assert "const std::unique_ptr<demo_optional_string_owned, decltype(&demo_optional_string_owned_clear)> owned(result, demo_optional_string_owned_clear);" in tasks_source
    assert "dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{" in tasks_source
    assert "PolyGlueObjcAsyncExecution *run = [[PolyGlueObjcAsyncExecution alloc] initWithCompletion:completion execution:execution contract:demo_worker_run_contract()];" in worker
    assert "(void)demo_worker_run_fail(run.completion, polyglue::ObjcBridge::asyncFailure(error));" in worker
    assert "PolyGlueObjcProvider *lent __attribute__((objc_precise_lifetime)) = polyglue::ObjcInterface<demo_handle_table>::lend(result, &lendError);" in worker
    assert "#import <polyglue/objc-async-execution-private.h>" in worker
    assert "objc-async" not in (objc / "demo-handle.mm").read_text(encoding="utf-8")


def test_callbacks_are_block_types_lent_and_wrapped_by_lifetime(tmp_path):
    source = 'callback Progress(done: int32, total: int32): void;\ncallback Transform(text: string): string;\ncallback Count(): int32;\ncallback Pick(): optional<int32>;\ninterface Tasks +cpp { run(report: Progress): int32; keep(@ownership("retained") report: Progress): void; once(@ownership("one-shot") report: Progress): void; apply(transform: Transform): string; count(counter: Count, pick: Pick): int32; }\ninterface Visitor +cpp +objc { walk(step: Count): int32; }'
    objc = generate(tmp_path, source)
    progress = (objc / "demo-progress.h").read_text(encoding="utf-8")
    transform = (objc / "demo-transform.h").read_text(encoding="utf-8")
    count = (objc / "demo-count.h").read_text(encoding="utf-8")
    pick = (objc / "demo-pick.h").read_text(encoding="utf-8")
    tasks = (objc / "demo-tasks.mm").read_text(encoding="utf-8")
    visitor = (objc / "demo-visitor.mm").read_text(encoding="utf-8")
    progress_source = (objc / "demo-progress.mm").read_text(encoding="utf-8")
    private = (objc / "records-private.h").read_text(encoding="utf-8")

    assert "typedef BOOL (^DemoProgress)(int32_t done, int32_t total, NSError * _Nullable * _Nullable error) NS_SWIFT_NAME(Progress);" in progress
    assert "typedef NSString * _Nullable (^DemoTransform)(NSString * text, NSError * _Nullable * _Nullable error) NS_SWIFT_NAME(Transform);" in transform
    assert "typedef BOOL (^DemoCount)(int32_t * result, NSError * _Nullable * _Nullable error) NS_SWIFT_NAME(Count);" in count
    assert "typedef BOOL (^DemoPick)(NSNumber * _Nullable * _Nonnull result, NSError * _Nullable * _Nullable error) NS_SWIFT_NAME(Pick);" in pick
    assert "polyglue::ObjcCallback<demo_progress_table>::lend(arg1, error);" in tasks
    assert "polyglue::ObjcCallback<demo_count_table>::wrap(arg1, false)" in visitor
    assert "provider(arg1, arg2, &error)" in progress_source
    assert "if (storedOwner != nil && !polyglue::ObjcBridge::check([storedOwner readOwner:&owner], error)) {" in progress_source
    assert "demo_progress_bind(context, &polyglue::ObjcTable<demo_progress_table>::table, cookie, polyglue::ObjcBridge::destroyProvider, &token);" in progress_source
    assert "static DemoProgress _Nullable wrap(::polyglue::abi::Token lease, bool retained);" in private
    assert '#import "demo-progress.h"' in (objc / "demo-tasks.h").read_text(encoding="utf-8")
    assert "ObjcInterface<demo_progress_table>" not in (objc / "records-private.h").read_text(encoding="utf-8")


def test_retained_callbacks_keep_their_own_owner(tmp_path):
    source = 'callback Progress(done: int32): void;\ninterface Listener +cpp +objc { keep(@ownership("retained") report: Progress): void; }'
    objc = generate(tmp_path, source)
    listener = (objc / "demo-listener.mm").read_text(encoding="utf-8")

    assert "polyglue::ObjcCallback<demo_progress_table>::wrap(arg1, true)" in listener


def test_an_importing_module_reaches_its_dependency_through_its_objective_c_module(tmp_path):
    objc = modules(tmp_path, "PantryKit")
    portion = (objc / "kitchen-portion.h").read_text(encoding="utf-8")
    kitchen = (objc / "kitchen-kitchen.h").read_text(encoding="utf-8")
    private = (objc / "records-private.h").read_text(encoding="utf-8")
    record = (objc / "kitchen-portion.mm").read_text(encoding="utf-8")
    modulemap = (objc / "module.modulemap").read_text(encoding="utf-8")

    assert '#import "pantry-objc.h"' in portion and '#import "pantry-objc.h"' in kitchen
    assert "PantryItem *item;" in portion
    assert "NSArray<PantryItem *> *" in portion
    assert "id<PantryScale>" in kitchen
    assert '#import "pantry-kit-private.h"' in private
    assert "[PantryItem class]" in private
    assert "options.measure = static_cast<PantryMeasure>(1);" in record
    assert 'umbrella header "kitchen-objc.h"' in modulemap and 'exclude header "kitchen-kit-private.h"' in modulemap
    # A header named after the module would be the C header of that module on a disk that ignores case.
    assert not (objc / "KitchenKit.h").exists()
    assert '#import "polyglue-pantry' not in portion


def test_a_dependency_needs_an_objective_c_include_prefix(tmp_path):
    with pytest.raises(SemanticError, match="Set targets.objc.include_prefix in module pantry"):
        modules(tmp_path, "PantryKit", include_prefix=False)


def test_streams_are_read_once_with_completion_blocks_and_boxed_items(tmp_path):
    source = "record Reading { value: int32; }\ninterface Sensor +cpp { readings(): Stream<Reading>; ticks(): Stream<int64>; labels(): Stream<optional<string>>; async batch(): Stream<string>; }"
    objc = generate(tmp_path, source)
    sensor = (objc / "demo-sensor.h").read_text(encoding="utf-8")
    reader = (objc / "records-private.h").read_text(encoding="utf-8")

    assert "#import <polyglue/objc-stream.h>" in sensor
    assert "- (nullable PolyGlueObjcStream<DemoReading *> *)readingsWithError:" in sensor
    assert "- (nullable PolyGlueObjcStream<NSNumber *> *)ticksWithError:" in sensor
    assert "- (nullable PolyGlueObjcStream<id> *)labelsWithError:" in sensor
    assert "void (^)(PolyGlueObjcStream<NSString *> * _Nullable result, NSError * _Nullable error)" in sensor
    assert "*item = @(event.value);" in reader
    assert "*item = polyglue::ObjcConversion<demo_optional_string>::toObjc(event.value) ?: [NSNull null];" in reader


# A stream an Objective-C implementation returns is pumped into a new native stream through a writer that unboxes each item.
def test_objc_implementations_produce_streams(tmp_path):
    objc = generate(tmp_path, "interface Feed +objc { numbers(): Stream<int64>; names(): Stream<optional<string>>; }")
    reader = (objc / "records-private.h").read_text(encoding="utf-8")
    interfaces = (objc / "demo-feed.mm").read_text(encoding="utf-8")

    assert "return static_cast<Status>(demo_stream_int64_offer(producer, capture.captureNumber<int64_t>(item)));" in reader
    assert "NSString * _Nullable payload = item == [NSNull null] ? nil : item;" in reader
    assert "[PolyGlueObjcStreamPump pump:value offer:&polyglue::ObjcStreamWriter<demo_stream_int64_event>::offer source:&source]" in interfaces
