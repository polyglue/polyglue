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


OVERLOAD_CASES = [
    ("interface Finder { find(number: int64): string; find(name: string): int64; }", "NATIVE_UNSUPPORTED", "Overloaded operation find needs @objc.name on every overload"),
    ('interface Finder { @objc.name("look") find(number: int64): string; @objc.name("look") find(name: string): int64; }', "NATIVE_NAME_COLLISION", "Native identifier collision: look"),
    ("interface Counter { count(): int32; countWithResult(value: int32): void; }", "OBJC_NAME_COLLISION", "Objective-C selector is already used in Counter: countWithResult:error:"),
]


def test_sets_and_maps_become_foundation_collections_with_checked_keys(tmp_path):
    source = "enum Tier { Basic = 0, Gold = 1, }\nrecord Account { tags: set<string>; limits: map<Tier, int64>; notes: optional<map<string, optional<int32>>>; }\ninterface Ledger { groups(values: map<int32, set<string>>): map<int32, set<string>>; tiers(values: set<Tier>): set<Tier>; switches(values: set<bool>): set<bool>; first(values: set<uint64>): Result<set<uint64>, map<string, int64>>; }"
    objc = generate(tmp_path, source)
    account = (objc / "polyglue-demo-value-account.h").read_text(encoding="utf-8")
    ledger = (objc / "polyglue-demo-interface-ledger.h").read_text(encoding="utf-8")
    private = (objc / "records-private.h").read_text(encoding="utf-8")

    assert "@property (nonatomic, readonly, copy) NSSet<NSString *> *tags;" in account
    assert "@property (nonatomic, readonly, copy) NSDictionary<NSNumber *, NSNumber *> *limits;" in account
    assert "@property (nonatomic, readonly, nullable, copy) NSDictionary<NSString *, id> *notes;" in account
    assert "- (nullable NSDictionary<NSNumber *, NSSet<NSString *> *> *)groups:(NSDictionary<NSNumber *, NSSet<NSString *> *> *)arg1" in ledger
    assert "- (nullable PolyGlueDemoUInt64SetStringInt64MapResult *)first:" in ledger
    assert "capture.captureNominal<polyglue_demo_enum_tier>(value, polyglue_private_valid_polyglue_demo_enum_tier)" in private
    assert "(polyglue_private_valid_polyglue_demo_enum_tier(value.items[index]) ? @(value.items[index]) : throw RuntimeError(Status::InvalidDescriptor))" in private
    assert "((value.items[index]) != 0 ? @YES : @NO)" in private
    assert "capture.captureBoolean(value)" in private
    assert "entry = [NSNull null];" in private
    assert "if (static_cast<uint64_t>(items.count) != value.count) {" in private
    assert "capture.requireObject(value, [NSDictionary class]);" in private


@pytest.mark.parametrize(("source", "code", "message"), OVERLOAD_CASES)
def test_objc_overloads_need_distinct_explicit_names(tmp_path, source, code, message):
    with pytest.raises(SemanticError, match=message) as error:
        generate(tmp_path, source)

    assert error.value.code == code


def test_objc_names_rename_methods_and_keep_the_c_contract(tmp_path):
    objc = generate(tmp_path, 'interface Finder { @objc.name("findByNumber") find(number: int64): string; @objc.name("findByName") find(name: string): int64; @objc.name("reset") clear(): void; }')
    finder = (objc / "polyglue-demo-interface-finder.h").read_text(encoding="utf-8")
    native = (objc.parent / "polyglue-native.h").read_text(encoding="utf-8")

    assert "- (nullable NSString *)findByNumber:(int64_t)arg1 error:" in finder
    assert "- (BOOL)findByName:(NSString *)arg1 result:(int64_t *)result error:" in finder
    assert "- (BOOL)resetWithError:" in finder
    assert "polyglue_demo_call_finder_find_int64(" in native
    assert "polyglue_demo_call_finder_find_string(" in native


def test_support_like_type_names_are_free_unless_the_module_imports_them(tmp_path):
    objc = generate(tmp_path, "record Error { code: int32; }\nrecord FieldValue { name: string; }\nrecord PolyGlueValue { amount: int64; }\nrecord ObjcProvider { flag: bool; }\nrecord ObjcDate { day: int32; }\nrecord ServiceObservation { open: bool; }")

    assert "NS_SWIFT_NAME(Error)" in (objc / "polyglue-demo-value-error.h").read_text(encoding="utf-8")
    assert (objc / "polyglue-demo-value-poly-glue-value.h").is_file()


@pytest.mark.parametrize(("source", "name"), [("record ObjcStatus { code: int32; }", "ObjcStatus"), ("record ObjcDate { day: date; }", "ObjcDate"), ("record ServiceObservation { open: bool; }\ninterface Store { open(): bool; }", "ServiceObservation"), ("record Self { value: int32; }", "Self")])
def test_imported_support_names_still_collide(tmp_path, source, name):
    with pytest.raises(SemanticError, match=f"Objective-C type conflicts with a Swift importer name or Foundation declaration: {name}") as error:
        generate(tmp_path, source)

    assert error.value.code == "OBJC_NAME_COLLISION"
