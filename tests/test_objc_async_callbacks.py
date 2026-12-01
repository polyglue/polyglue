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
    (pantry / "module.yaml").write_text(f"module:\n  name: pantry\nsources: [pantry.idl]\ntargets:\n  objc:\n    module: {pantry_module}\n    prefix: PolyGluePantry\n{prefix}", encoding="utf-8")
    (kitchen / "kitchen.idl").write_text("import pantry.{Item, Measure, Scale};\nrecord Portion { item: Item; measure: Measure = Measure.Gram; extras: list<Item>; }\ninterface Kitchen +cpp { static create(): Kitchen; weigh(scale: Scale, portion: Portion): Item; }", encoding="utf-8")
    (kitchen / "module.yaml").write_text("module:\n  name: kitchen\nsources: [kitchen.idl]\ndependencies:\n  pantry: {path: ../pantry/module.yaml}\ntargets:\n  objc:\n    module: KitchenBindings\n    prefix: PolyGlueKitchen\n", encoding="utf-8")
    output = tmp_path / "out"
    Compiler.from_file(kitchen / "module.yaml").generate("objc", output)
    return output / "objc"


def test_async_operations_take_completion_blocks_that_swift_imports_as_async(tmp_path):
    source = "record Job { name: string; }\ninterface Handle +cpp { label(): string; }\ninterface Tasks +cpp { async count(job: Job): int32; async echo(job: Job): Job; async reset(): void; async find(name: string): optional<string>; async open(name: string): Handle; async flag(on: bool): bool; }\ninterface Worker +cpp +objc { async run(job: Job): int32; async reset(): void; async find(name: string): optional<string>; async open(name: string): Handle; }"
    objc = generate(tmp_path, source)
    tasks = (objc / "polyglue-demo-interface-tasks.h").read_text(encoding="utf-8")
    tasks_source = (objc / "polyglue-demo-interface-tasks.mm").read_text(encoding="utf-8")
    worker = (objc / "polyglue-demo-interface-worker.mm").read_text(encoding="utf-8")

    assert "- (void)count:(PolyGlueDemoJob *)arg1 completion:(NS_SWIFT_SENDABLE void (^)(int32_t result, NSError * _Nullable error))completion NS_SWIFT_NAME(count(_:completion:)) NS_SWIFT_ASYNC_NAME(count(_:));" in tasks
    assert "- (void)resetWithCompletion:(NS_SWIFT_SENDABLE void (^)(NSError * _Nullable error))completion NS_SWIFT_NAME(reset(completion:)) NS_SWIFT_ASYNC_NAME(reset());" in tasks
    assert "void (^)(NSString * _Nullable_result result, NSError * _Nullable error)" in tasks
    assert "void (^)(PolyGlueDemoHandle * _Nullable result, NSError * _Nullable error)" in tasks
    assert "using CompletionPolyglueDemoCallTasksCount = void (^)(int32_t result, NSError * _Nullable error);" in tasks_source
    assert "polyglue_demo_async_tasks_count_start_completion_tracked(context, owner, polyglue::ObjcConversion<polyglue_demo_value_job>::fromObjc(arg1, capture), deliverPolyglueDemoCallTasksCount, user, operation);" in tasks_source
    assert "value = polyglue::ObjcInterface<polyglue_demo_interface_handle_table>::adopt(*result);" in tasks_source
    assert "const std::unique_ptr<polyglue_owned_polyglue_demo_optional_string, decltype(&polyglue_owned_polyglue_demo_optional_string_clear)> owned(result, polyglue_owned_polyglue_demo_optional_string_clear);" in tasks_source
    assert "dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{" in tasks_source
    assert "PolyGlueObjcAsyncExecution *run = [[PolyGlueObjcAsyncExecution alloc] initWithCompletion:completion execution:execution contract:polyglue_demo_async_worker_run_contract()];" in worker
    assert "(void)polyglue_demo_async_worker_run_fail(run.completion, polyglue::ObjcBridge::asyncFailure(error));" in worker
    assert "PolyGlueObjcProvider *lent __attribute__((objc_precise_lifetime)) = polyglue::ObjcInterface<polyglue_demo_interface_handle_table>::lend(result, &lendError);" in worker
    assert "#import <polyglue/objc-async-execution-private.h>" in worker
    assert "objc-async" not in (objc / "polyglue-demo-interface-handle.mm").read_text(encoding="utf-8")


def test_callbacks_are_block_types_lent_and_wrapped_by_lifetime(tmp_path):
    source = 'callback Progress(done: int32, total: int32): void;\ncallback Transform(text: string): string;\ncallback Count(): int32;\ncallback Pick(): optional<int32>;\ninterface Tasks +cpp { run(report: Progress): int32; keep(@ownership("retained") report: Progress): void; once(@ownership("one-shot") report: Progress): void; apply(transform: Transform): string; count(counter: Count, pick: Pick): int32; }\ninterface Visitor +cpp +objc { walk(step: Count): int32; }'
    objc = generate(tmp_path, source)
    progress = (objc / "polyglue-demo-callback-progress.h").read_text(encoding="utf-8")
    transform = (objc / "polyglue-demo-callback-transform.h").read_text(encoding="utf-8")
    count = (objc / "polyglue-demo-callback-count.h").read_text(encoding="utf-8")
    pick = (objc / "polyglue-demo-callback-pick.h").read_text(encoding="utf-8")
    tasks = (objc / "polyglue-demo-interface-tasks.mm").read_text(encoding="utf-8")
    visitor = (objc / "polyglue-demo-interface-visitor.mm").read_text(encoding="utf-8")
    progress_source = (objc / "polyglue-demo-callback-progress.mm").read_text(encoding="utf-8")
    private = (objc / "interfaces-private.h").read_text(encoding="utf-8")

    assert "typedef BOOL (^PolyGlueDemoProgress)(int32_t arg1, int32_t arg2, NSError * _Nullable * _Nullable error) NS_SWIFT_NAME(Progress);" in progress
    assert "typedef NSString * _Nullable (^PolyGlueDemoTransform)(NSString * arg1, NSError * _Nullable * _Nullable error) NS_SWIFT_NAME(Transform);" in transform
    assert "typedef BOOL (^PolyGlueDemoCount)(int32_t * result, NSError * _Nullable * _Nullable error) NS_SWIFT_NAME(Count);" in count
    assert "typedef BOOL (^PolyGlueDemoPick)(NSNumber * _Nullable * _Nonnull result, NSError * _Nullable * _Nullable error) NS_SWIFT_NAME(Pick);" in pick
    assert "polyglue::ObjcCallback<polyglue_demo_callback_progress_table>::lend(arg1, error);" in tasks
    assert "polyglue::ObjcCallback<polyglue_demo_callback_count_table>::wrap(arg1, false)" in visitor
    assert "provider(arg1, arg2, &error)" in progress_source
    assert "if (storedOwner != nil && !polyglue::ObjcBridge::check([storedOwner readOwner:&owner], error)) {" in progress_source
    assert "polyglue_demo_callback_progress_bind(context, &polyglue::ObjcTable<polyglue_demo_callback_progress_table>::table, cookie, polyglue::ObjcBridge::destroyProvider, &token);" in progress_source
    assert "static PolyGlueDemoProgress _Nullable wrap(polyglue_token lease, bool retained);" in private
    assert '#import "polyglue-demo-callback-progress.h"' in (objc / "polyglue-demo-interface-tasks.h").read_text(encoding="utf-8")
    assert "ObjcInterface<polyglue_demo_callback_progress_table>" not in (objc / "records-private.h").read_text(encoding="utf-8")


def test_retained_callbacks_keep_their_own_owner(tmp_path):
    source = 'callback Progress(done: int32): void;\ninterface Listener +cpp +objc { keep(@ownership("retained") report: Progress): void; }'
    objc = generate(tmp_path, source)
    listener = (objc / "polyglue-demo-interface-listener.mm").read_text(encoding="utf-8")

    assert "polyglue::ObjcCallback<polyglue_demo_callback_progress_table>::wrap(arg1, true)" in listener


def test_an_importing_module_reaches_its_dependency_through_its_objective_c_module(tmp_path):
    objc = modules(tmp_path, "PantryBindings")
    portion = (objc / "polyglue-kitchen-value-portion.h").read_text(encoding="utf-8")
    kitchen = (objc / "polyglue-kitchen-interface-kitchen.h").read_text(encoding="utf-8")
    private = (objc / "records-private.h").read_text(encoding="utf-8")
    record = (objc / "polyglue-kitchen-value-portion.mm").read_text(encoding="utf-8")
    modulemap = (objc / "module.modulemap").read_text(encoding="utf-8")

    assert '#import "PantryBindings.h"' in portion and '#import "PantryBindings.h"' in kitchen
    assert "PolyGluePantryItem *item;" in portion
    assert "NSArray<PolyGluePantryItem *> *" in portion
    assert "id<PolyGluePantryScale>" in kitchen
    assert '#import "pantry-bindings-private.h"' in private
    assert "[PolyGluePantryItem class]" in private
    assert "options.measure = static_cast<PolyGluePantryMeasure>(1);" in record
    assert 'header "KitchenBindings.h"' in modulemap and 'exclude header "kitchen-bindings-private.h"' in modulemap
    assert (objc / "KitchenBindings.h").read_text(encoding="utf-8").endswith('#import "polyglue-objc.h"\n')
    assert '#import "polyglue-pantry' not in portion


def test_renaming_the_dependency_module_renames_the_generated_imports(tmp_path):
    objc = modules(tmp_path, "StoreBindings")
    portion = (objc / "polyglue-kitchen-value-portion.h").read_text(encoding="utf-8")

    assert '#import "StoreBindings.h"' in portion and "PantryBindings" not in portion
    assert '#import "store-bindings-private.h"' in (objc / "records-private.h").read_text(encoding="utf-8")


def test_a_dependency_needs_an_objective_c_include_prefix(tmp_path):
    with pytest.raises(SemanticError, match="Set targets.objc.include_prefix in module pantry"):
        modules(tmp_path, "PantryBindings", include_prefix=False)
