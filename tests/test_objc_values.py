import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = """
enum Shelf { Front = 0, Back = 1 }
flags Tag { Fresh = 1, Sale = 2 }
enum Fault { Missing = 1 }
record Book { title: string; shelf: Shelf; }
record Box { books: list<Book>; tags: list<Tag>; }
const LOWEST: int64 = -9223372036854775808;
const ratioValue: float32 = -0.0;
const OPEN: bool = false;
const greeting: string = "a\\u0000b";
const FAVORITE: Shelf = Shelf.Back;
const SPECIAL: Tag = Tag.Sale;
const SHELVES: list<Shelf> = [Shelf.Back];
const WORDS: list<string> = ["one"];
const LIMITS: array<int64> = [-9223372036854775808];
const NONE: array<int32> = [];
interface Reader +cpp +objc { read(book: Book): int32; }
interface Store +cpp {
    static create(): Store;
    find(title: string): Result<Book, Fault>;
    remove(): Result<void, Fault>;
    flag(): Result<bool, Fault>;
    words(): Result<list<string>, string>;
    maybe(): Result<optional<int32>, bytes>;
    numbers(): Result<list<int64>, Fault>;
    ratio(): Result<float64, Fault>;
    readers(values: list<Reader>): list<Reader>;
    groups(values: list<list<Book>>): list<optional<Book>>;
    shelves(values: list<Shelf>): list<Tag>;
}
"""


def generate(tmp_path, source):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: shop}\nsources: [shop.idl]\ntargets:\n  objc: {}\n", encoding="utf-8")
    (tmp_path / "shop.idl").write_text(source, encoding="utf-8")
    output = tmp_path / "objc"
    Compiler.from_file(config).generate("objc", output)
    return output / "objc"


def read(directory, name):
    return (directory / name).read_text(encoding="utf-8")


def test_objc_results_are_tagged_classes_that_keep_business_failures_apart_from_errors(tmp_path):
    objc = generate(tmp_path, SOURCE)

    result = read(objc, "shop-result-4-book-fault.h")
    assert "NS_SWIFT_NAME(BookFaultResult)" in result
    assert "@property (nonatomic, readonly, nullable, strong) ShopBook *value;" in result
    assert "@property (nonatomic, readonly) ShopFault error;" in result
    assert "+ (instancetype)successWithValue:(ShopBook *)value NS_SWIFT_NAME(success(_:));" in result
    assert "+ (instancetype)success NS_SWIFT_NAME(success());" in read(objc, "shop-result-4-void-fault.h")
    names = sorted(path.name for path in objc.glob("shop-result-*.h"))
    headers = "".join(read(objc, name) for name in names)
    for expected in ("BoolFaultResult", "StringListStringResult", "Int32OptionalBytesResult", "Int64ListFaultResult", "Float64FaultResult"):
        assert f"NS_SWIFT_NAME({expected})" in headers

    conversions = read(objc, "records-private.h")
    assert "inline shop_result_4_void_fault ObjcConversion<shop_result_4_void_fault>::fromObjc" in conversions
    assert "return shop_result_4_void_fault_success();" in conversions
    assert "capture.requireExactObject(value, [ShopBookFaultResult class]);" in conversions
    interface = read(objc, "shop-store.h")
    assert "- (nullable ShopBookFaultResult *)find:(NSString *)title error:" in interface
    assert '#import "shop-result-4-book-fault.h"' in interface


def test_objc_lists_of_records_references_and_enums_validate_every_element(tmp_path):
    objc = generate(tmp_path, SOURCE)

    interface = read(objc, "shop-store.h")
    assert "- (nullable NSArray<id<ShopReader>> *)readers:(NSArray<id<ShopReader>> *)values error:" in interface
    assert "- (nullable NSArray<id> *)groups:(NSArray<NSArray<ShopBook *> *> *)values error:" in interface
    assert "- (nullable NSArray<NSNumber *> *)shelves:(NSArray<NSNumber *> *)values error:" in interface
    box = read(objc, "shop-box.h")
    assert "@property (nonatomic, readonly, copy) NSArray<ShopBook *> *books;" in box
    assert "@class ShopBook;" in box

    conversions = read(objc, "records-private.h")
    assert "if (![value conformsToProtocol:@protocol(ShopReader)])" in conversions
    assert "[items addObject:item == nil ? [NSNull null] : item];" in conversions
    assert "capture.requireValues<shop_shelf>(view, polyglue_private_valid_shop_shelf);" in conversions
    assert "polyglue::ObjcScalarLists::readNominal<shop_tag, polyglue_private_valid_shop_tag>(owner, ::polyglue::abi::listU32)" in conversions


def test_objc_constants_keep_exact_values_and_immutable_collections(tmp_path):
    objc = generate(tmp_path, SOURCE)

    header = read(objc, "constants.h")
    assert "static const int64_t ShopLowest NS_SWIFT_NAME(lowest) = INT64_MIN;" in header
    assert "static const float ShopRatioValue NS_SWIFT_NAME(ratioValue) = (-0x0.0p+0f);" in header
    assert "static const BOOL ShopOpen NS_SWIFT_NAME(open) = NO;" in header
    assert "static const ShopShelf ShopFavorite NS_SWIFT_NAME(favorite) = ShopShelfBack;" in header
    assert "static const ShopTag ShopSpecial NS_SWIFT_NAME(special) = ((ShopTag)UINT32_C(2));" in header
    assert "FOUNDATION_EXPORT NSString *const ShopGreeting NS_SWIFT_NAME(greeting);" in header
    assert '#import "shop-array-int64.h"' in header
    source = read(objc, "constants.mm")
    assert 'NSString *const ShopGreeting = [[NSString alloc] initWithBytes:"a\\000b" length:3 encoding:NSUTF8StringEncoding];' in source
    assert "NSArray<NSNumber *> *const ShopShelves = @[@(ShopShelfBack)];" in source
    assert "static const int64_t shopLimitsValues[] = { INT64_MIN };" in source
    assert "ShopInt32Array *const ShopNone = [[ShopInt32Array alloc] initWithValues:nullptr count:0 error:nil];" in source
    assert '#import "constants.h"' in read(objc, "shop-objc.h")


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("enum Fault { Missing = 1 } record BoolFaultResult { value: bool; } interface Store +cpp { static create(): Store; flag(): Result<bool, Fault>; }", "Objective-C result symbol is already used: ShopBoolFaultResult"),
        ("record Answer { value: int32; } const ANSWER: int32 = 1;", "Objective-C constant symbol is already used: ShopAnswer"),
    ],
)
def test_objc_rejects_colliding_result_and_constant_symbols(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message):
        generate(tmp_path, source)
