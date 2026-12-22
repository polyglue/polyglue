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
    animal = read(objc, "demo-animal.h")
    dog = read(objc, "demo-dog.h")
    dog_source = read(objc, "demo-dog.mm")
    named_source = read(objc, "demo-named.mm")

    assert '#import "demo-named.h"' in animal
    # A derived protocol adopts the marker, so a base module finds it through the runtime even when a module importing the base declares it.
    assert "@protocol DemoAnimal <DemoNamed, PolyGlueObjcInherited>" in animal
    assert "@protocol DemoDog <DemoAnimal, PolyGlueObjcInherited>" in dog
    assert "+ (nullable id<DemoDog>)cast:(id<DemoNamed>)value error:(NSError * _Nullable * _Nullable)error __attribute__((swift_error(nonnull_error))) NS_SWIFT_NAME(cast(_:));" in dog
    named_table = "{ {::polyglue::abi::abiVersion, sizeof(demo_named_table)}, provideDemoNamedName }"
    animal_table = f"{{ {{::polyglue::abi::abiVersion, sizeof(demo_animal_table)}}, {named_table}, provideDemoAnimalLegs }}"
    assert f"table = {{ {{::polyglue::abi::abiVersion, sizeof(demo_dog_table)}}, {animal_table}, provideDemoDogBark }};" in dog_source
    assert "@interface POLYGLUE_Private_demo_dog : NSObject <DemoDog, PolyGlueObjcOwned>" in dog_source
    assert "demo_named_name(owner" in dog_source
    assert "polyglue_provider_supports(owner, demo_dog_contract(), sizeof(demo_dog_table), nullptr)" in dog_source
    assert "if (!polyglue::ObjcInheritance::lend(value, @protocol(DemoNamed), &derived, error)) {" in named_source
    assert "@interface DemoDogService () <PolyGlueObjcLending>" in dog_source and "+ (PolyGlueObjcProvider *)polyglueLend:(id)value error:(NSError **)error {" in dog_source


def test_call_only_hierarchies_subclass_their_base_class_and_cast_by_class(tmp_path):
    source = "interface Shape +cpp { area(): float64; }\ninterface Square : Shape +cpp { static create(side: float64): Square; side(): float64; }\ninterface Named { name(): string; }\ninterface Label : Named +cpp { text(): string; }"
    objc = generate(tmp_path, source)
    shape = read(objc, "demo-shape.h")
    square = read(objc, "demo-square.h")
    label = read(objc, "demo-label.h")
    square_source = read(objc, "demo-square.mm")
    label_source = read(objc, "demo-label.mm")
    private = read(objc, "interfaces-private.h")

    # A call-only class stays open, because a module that imports this one may derive from it.
    assert "@interface DemoShape : NSObject" in shape and "objc_subclassing_restricted" not in shape.split("@interface DemoShape :")[0].split("NS_SWIFT_NAME(Shape)")[1]
    assert "NS_SWIFT_NAME(Square)\n@interface DemoSquare : DemoShape" in square
    assert "+ (nullable DemoSquare *)cast:(DemoShape *)value error:" in square
    assert "self = [super initWithPolyglueOwner:owner];" in square_source and "- (PolyGlueObjcProvider *)polyglueOwner" not in square_source
    assert "if ([value isKindOfClass:[DemoSquare class]]) {" in square_source
    assert "demo_shape_area" not in square_source
    assert "@interface DemoLabel : NSObject <DemoNamed>" in label
    assert "demo_named_name(owner" in label_source
    assert "@interface DemoSquare ()\n- (instancetype)initWithPolyglueOwner:(PolyGlueObjcProvider *)owner;\n@end" in private
    assert "@interface DemoShape () <PolyGlueObjcOwned>" in private


def test_an_interface_objective_c_implements_cannot_inherit_one_it_only_calls(tmp_path):
    with pytest.raises(SemanticError, match="Interface Square is implemented in Objective-C but inherits Shape, which Objective-C only calls"):
        generate(tmp_path, "interface Shape +cpp { area(): float64; }\ninterface Square : Shape { side(): float64; }")


def test_generic_instances_become_classes_named_after_their_c_names(tmp_path):
    source = "record User { id: uint64; }\nrecord Page<T> { items: list<T>; total: int64; }\nrecord Pair<A, B> { first: A; second: B; }\nspecialize Page<User> as UserPage;\ninterface Directory +cpp { users(): UserPage; pair(left: Pair<User, int32>): Page<Page<int32>>; }"
    objc = generate(tmp_path, source)
    directory = read(objc, "demo-directory.h")

    assert "- (nullable DemoPageUser *)usersWithError:" in directory
    assert "- (nullable DemoPagePageInt32 *)pair:(DemoPairUserInt32 *)left error:" in directory
    assert "@interface DemoPageUser : NSObject" in read(objc, "demo-page-user.h")


def test_cancellation_tokens_and_the_cancellable_start_use_the_support_classes(tmp_path):
    source = "interface Watcher +objc { observe(cancellation: CancellationToken): bool; }\ninterface Downloader +cpp { probe(size: int32, cancellation: CancellationToken): int32; async download(size: int32, cancellation: CancellationToken): int32; async hold(): int32; }"
    objc = generate(tmp_path, source)
    downloader = read(objc, "demo-downloader.h")
    downloader_source = read(objc, "demo-downloader.mm")
    watcher_source = read(objc, "demo-watcher.mm")

    assert "#import <polyglue/objc-cancellation.h>" in downloader
    assert "- (BOOL)probe:(int32_t)size cancellation:(PolyGlueObjcCancellationToken *)cancellation result:(int32_t *)result error:" in downloader
    assert "- (PolyGlueObjcAsyncCall *)startDownload:(int32_t)size cancellation:(PolyGlueObjcCancellationToken *)cancellation completion:(NS_SWIFT_SENDABLE void (^)(int32_t result, NSError * _Nullable error))completion NS_SWIFT_NAME(startDownload(_:cancellation:completion:));" in downloader
    assert "- (PolyGlueObjcAsyncCall *)startHoldWithCompletion:(NS_SWIFT_SENDABLE void (^)(int32_t result, NSError * _Nullable error))completion NS_SWIFT_NAME(startHold(completion:));" in downloader
    assert "#import <polyglue/objc-cancellation-private.h>" in downloader_source
    assert "[arg2 token]" in downloader_source
    assert "return [[PolyGlueObjcAsyncCall alloc] initWithOperation:operation];" in downloader_source
    assert "polyglue::ObjcCancellation::retain(arg1)" in watcher_source


def test_a_type_named_like_a_cancellation_support_class_is_rejected(tmp_path):
    with pytest.raises(SemanticError, match="ObjcAsyncCall"):
        generate(tmp_path, "record ObjcAsyncCall { id: int32; }\ninterface Tasks +cpp { async run(): void; }")
