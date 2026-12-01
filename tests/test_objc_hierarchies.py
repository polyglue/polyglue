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


def read(objc: Path, name: str) -> str:
    return (objc / name).read_text(encoding="utf-8")


def test_implementable_interfaces_inherit_protocols_embed_base_tables_and_lend_their_most_derived_contract(tmp_path):
    source = "interface Named { name(): string; }\ninterface Animal : Named { legs(): int32; }\ninterface Dog : Animal { bark(times: int32): string; }"
    objc = generate(tmp_path, source)
    animal = read(objc, "polyglue-demo-interface-animal.h")
    dog = read(objc, "polyglue-demo-interface-dog.h")
    dog_source = read(objc, "polyglue-demo-interface-dog.mm")
    named_source = read(objc, "polyglue-demo-interface-named.mm")

    assert '#import "polyglue-demo-interface-named.h"' in animal
    assert "@protocol PolyGlueDemoAnimal <PolyGlueDemoNamed>" in animal
    assert "@protocol PolyGlueDemoDog <PolyGlueDemoAnimal>" in dog
    assert "+ (nullable id<PolyGlueDemoDog>)cast:(id<PolyGlueDemoNamed>)value error:(NSError * _Nullable * _Nullable)error __attribute__((swift_error(nonnull_error))) NS_SWIFT_NAME(cast(_:));" in dog
    named_table = "{ {POLYGLUE_ABI_VERSION, sizeof(polyglue_demo_interface_named_table)}, providePolyglueDemoCallNamedName }"
    animal_table = f"{{ {{POLYGLUE_ABI_VERSION, sizeof(polyglue_demo_interface_animal_table)}}, {named_table}, providePolyglueDemoCallAnimalLegs }}"
    assert f"table = {{ {{POLYGLUE_ABI_VERSION, sizeof(polyglue_demo_interface_dog_table)}}, {animal_table}, providePolyglueDemoCallDogBark }};" in dog_source
    assert "@interface POLYGLUE_Private_polyglue_demo_interface_dog : NSObject <PolyGlueDemoDog, PolyGlueObjcOwned>" in dog_source
    assert "polyglue_demo_call_named_name(owner" in dog_source
    assert "polyglue_provider_supports(owner, polyglue_demo_interface_dog_contract(), sizeof(polyglue_demo_interface_dog_table))" in dog_source
    assert named_source.index("conformsToProtocol:@protocol(PolyGlueDemoDog)") < named_source.index("conformsToProtocol:@protocol(PolyGlueDemoAnimal)")
    assert '#import "polyglue-demo-interface-dog.h"' in named_source


def test_call_only_hierarchies_subclass_their_base_class_and_cast_by_class(tmp_path):
    source = "interface Shape +cpp { area(): float64; }\ninterface Square : Shape +cpp { static create(side: float64): Square; side(): float64; }\ninterface Named { name(): string; }\ninterface Label : Named +cpp { text(): string; }"
    objc = generate(tmp_path, source)
    shape = read(objc, "polyglue-demo-interface-shape.h")
    square = read(objc, "polyglue-demo-interface-square.h")
    label = read(objc, "polyglue-demo-interface-label.h")
    square_source = read(objc, "polyglue-demo-interface-square.mm")
    label_source = read(objc, "polyglue-demo-interface-label.mm")
    private = read(objc, "interfaces-private.h")

    assert "@interface PolyGlueDemoShape : NSObject" in shape and "objc_subclassing_restricted" not in shape.split("@interface PolyGlueDemoShape :")[0].split("NS_SWIFT_NAME(Shape)")[1]
    assert "__attribute__((objc_subclassing_restricted))\n@interface PolyGlueDemoSquare : PolyGlueDemoShape" in square
    assert "+ (nullable PolyGlueDemoSquare *)cast:(PolyGlueDemoShape *)value error:" in square
    assert "self = [super initWithPolyglueOwner:owner];" in square_source and "- (PolyGlueObjcProvider *)polyglueOwner" not in square_source
    assert "if ([value isKindOfClass:[PolyGlueDemoSquare class]]) {" in square_source
    assert "polyglue_demo_call_shape_area" not in square_source
    assert "@interface PolyGlueDemoLabel : NSObject <PolyGlueDemoNamed>" in label
    assert "polyglue_demo_call_named_name(owner" in label_source
    assert "@interface PolyGlueDemoSquare ()\n- (instancetype)initWithPolyglueOwner:(PolyGlueObjcProvider *)owner;\n@end" in private
    assert "@interface PolyGlueDemoShape () <PolyGlueObjcOwned>" in private


def test_an_interface_objective_c_implements_cannot_inherit_one_it_only_calls(tmp_path):
    with pytest.raises(SemanticError, match="Interface Square is implemented in Objective-C but inherits Shape, which Objective-C only calls"):
        generate(tmp_path, "interface Shape +cpp { area(): float64; }\ninterface Square : Shape { side(): float64; }")


def test_generic_instances_become_classes_named_after_their_c_names(tmp_path):
    source = "record User { id: uint64; }\nrecord Page<T> { items: list<T>; total: int64; }\nrecord Pair<A, B> { first: A; second: B; }\nspecialize Page<User> as UserPage;\ninterface Directory +cpp { users(): UserPage; pair(left: Pair<User, int32>): Page<Page<int32>>; }"
    objc = generate(tmp_path, source)
    directory = read(objc, "polyglue-demo-interface-directory.h")

    assert "- (nullable PolyGlueDemoPageUser *)usersWithError:" in directory
    assert "- (nullable PolyGlueDemoPagePageInt32 *)pair:(PolyGlueDemoPairUserInt32 *)arg1 error:" in directory
    assert "@interface PolyGlueDemoPageUser : NSObject" in read(objc, "polyglue-demo-value-page-user.h")


def test_cancellation_tokens_and_the_cancellable_start_use_the_support_classes(tmp_path):
    source = "interface Watcher +objc { observe(cancellation: CancellationToken): bool; }\ninterface Downloader +cpp { probe(size: int32, cancellation: CancellationToken): int32; async download(size: int32, cancellation: CancellationToken): int32; async hold(): int32; }"
    objc = generate(tmp_path, source)
    downloader = read(objc, "polyglue-demo-interface-downloader.h")
    downloader_source = read(objc, "polyglue-demo-interface-downloader.mm")
    watcher_source = read(objc, "polyglue-demo-interface-watcher.mm")

    assert "#import <polyglue/objc-cancellation.h>" in downloader
    assert "- (BOOL)probe:(int32_t)arg1 cancellation:(PolyGlueObjcCancellationToken *)arg2 result:(int32_t *)result error:" in downloader
    assert "- (PolyGlueObjcAsyncCall *)startDownload:(int32_t)arg1 cancellation:(PolyGlueObjcCancellationToken *)arg2 completion:(NS_SWIFT_SENDABLE void (^)(int32_t result, NSError * _Nullable error))completion NS_SWIFT_NAME(startDownload(_:cancellation:completion:));" in downloader
    assert "- (PolyGlueObjcAsyncCall *)startHoldWithCompletion:(NS_SWIFT_SENDABLE void (^)(int32_t result, NSError * _Nullable error))completion NS_SWIFT_NAME(startHold(completion:));" in downloader
    assert "#import <polyglue/objc-cancellation-private.h>" in downloader_source
    assert "[arg2 token]" in downloader_source
    assert "return [[PolyGlueObjcAsyncCall alloc] initWithOperation:operation];" in downloader_source
    assert "polyglue::ObjcCancellation::retain(arg1)" in watcher_source


def test_a_type_named_like_a_cancellation_support_class_is_rejected(tmp_path):
    with pytest.raises(SemanticError, match="ObjcAsyncCall"):
        generate(tmp_path, "record ObjcAsyncCall { id: int32; }\ninterface Tasks +cpp { async run(): void; }")
