import pytest
from objc_output import objc_output

from polyglue.semantic_error import SemanticError

SHOP = """
/// A size.
enum Size { Small = 1, Large = 2 }
flags Rights { Read = 1, Write = 2 }
/// One product.
record Item { id: int64; name: string; size: Size; price: optional<float64>; tags: list<string>; }
variant Payment { Cash; Card: string; Gift: Item; }
/// Called when the cart changes.
callback Changed(item: Item): void;
interface Cart +cpp {
    static create(): Cart;
    /// Adds an item.
    add(item: Item): int32;
    items(): list<Item>;
    find(name: string): optional<Item>;
    async checkout(coupon: optional<string>): string;
    watch(changed: Changed): void;
}
interface Clock { now(): timestamp; async tick(count: int32): void; }
"""


def test_a_public_header_holds_only_its_type(tmp_path):
    files = objc_output(tmp_path, SHOP)

    assert files["demo-size.h"] == "#import <Foundation/Foundation.h>\n\n/// A size.\ntypedef NS_CLOSED_ENUM(int32_t, DemoSize) {\n    DemoSizeSmall = 1,\n    DemoSizeLarge = 2,\n} NS_SWIFT_NAME(Size);\n"
    assert "typedef NS_OPTIONS(uint32_t, DemoRights) {\n    DemoRightsRead = 1u," in files["demo-rights.h"]
    assert files["demo-item.h"] == (
        '#import <Foundation/Foundation.h>\n#import "demo-size.h"\n\nNS_ASSUME_NONNULL_BEGIN\n\n/// One product.\nNS_SWIFT_NAME(Item)\n@interface DemoItem : NSObject\n'
        "@property (nonatomic, readonly) int64_t id;\n@property (nonatomic, readonly, copy) NSString *name;\n@property (nonatomic, readonly) DemoSize size;\n@property (nonatomic, readonly, nullable) NSNumber *price;\n@property (nonatomic, readonly, copy) NSArray<NSString *> *tags;\n"
        "+ (instancetype)new NS_UNAVAILABLE;\n- (instancetype)init NS_UNAVAILABLE;\n"
        "- (instancetype)initWithId:(int64_t)idValue name:(NSString *)name size:(DemoSize)size price:(nullable NSNumber *)price tags:(NSArray<NSString *> *)tags NS_DESIGNATED_INITIALIZER;\n@end\n\nNS_ASSUME_NONNULL_END\n"
    )
    assert "typedef BOOL (^DemoChanged)(DemoItem *item, NSError **error) NS_SWIFT_NAME(Changed);" in files["demo-changed.h"]
    assert files["demo-cart.h"].partition("NS_ASSUME_NONNULL_BEGIN\n\n")[2] == (
        "NS_SWIFT_NAME(Cart)\n@interface DemoCart : NSObject\n+ (instancetype)new NS_UNAVAILABLE;\n- (instancetype)init NS_UNAVAILABLE;\n+ (nullable DemoCart *)createWithError:(NSError **)error;\n/// Adds an item.\n- (BOOL)add:(DemoItem *)item result:(int32_t *)result error:(NSError **)error;\n"
        "- (nullable NSArray<DemoItem *> *)itemsWithError:(NSError **)error;\n- (BOOL)find:(NSString *)name result:(DemoItem *_Nullable *_Nonnull)result error:(NSError **)error;\n"
        "- (void)checkout:(nullable NSString *)coupon completion:(void (^)(NSString *_Nullable result, NSError *_Nullable error))completion;\n- (BOOL)watch:(DemoChanged)changed error:(NSError **)error;\n@end\n\nNS_ASSUME_NONNULL_END\n"
    )
    assert "@protocol DemoClock <NSObject>\n- (nullable NSDate *)nowWithError:(NSError **)error;\n- (void)tick:(int32_t)count completion:(void (^)(NSError *_Nullable error))completion;\n@end" in files["demo-clock.h"]
    assert "+ (instancetype)cash;\n+ (instancetype)card:(NSString *)value;\n+ (instancetype)gift:(DemoItem *)value;" in files["demo-payment.h"]
    assert "@property (nonatomic, readonly) DemoPaymentTag tag;\n@property (nonatomic, readonly, nullable, copy) NSString *card;" in files["demo-payment.h"]
    # Only the support a signature names appears in a public file, and the module map lists every one of them.
    public = {name: text for name, text in files.items() if name.endswith(".h")}
    assert all("polyglue" not in text.replace("<polyglue/objc/object.h>", "") for text in public.values())
    assert files["module.modulemap"] == "module Demo {\n" + "".join(f'    header "{name}"\n' for name in sorted(public)) + "    export *\n}\n"


def test_the_bridge_names_only_the_members_of_the_module(tmp_path):
    files = objc_output(tmp_path, SHOP)
    item = files["internal/demo-module-types.hpp"]

    assert "static auto fields(DemoItem *object) { return std::tuple([object id], [object name], [object size], [object price], [object tags]); }" in item and "using Types" not in item
    assert "polyglue::objc::Equality<demo::Item>::equal(self, object);" in files["internal/demo-item.mm"]
    assert "storedTags = [tags copy];" in files["internal/demo-item.mm"] and "storedPrice = price;" in files["internal/demo-item.mm"]
    assert "[](NSString *value) { return [DemoPayment card:value]; }," in files["internal/demo-module-types.hpp"] and "std::tuple(nullptr, [object card], [object gift])" in files["internal/demo-module-types.hpp"]
    assert 'struct Changed : polyglue::objc::Callback<"demo.Changed", demo::Changed, DemoChanged> {};' in files["internal/demo-module-types.hpp"]

    cart = files["internal/demo-cart.mm"]
    assert "- (BOOL)add:(DemoItem *)item result:(int32_t *)result error:(NSError **)error {\n    return Function<CartMethods::Add>::call(self, item, result, error);\n}" in cart
    assert "    Function<CartMethods::Checkout>::start(self, coupon, completion);" in cart and "Function<CartMethods::Create>::call(error);" in cart
    # C++ has one type for two callbacks, so the signature names the one of this method.
    assert "Function<CartMethods::Watch, void(demo::objc::Changed)>::call(self, changed, error);" in cart
    assert "static id type() { return [DemoCart class]; }" in cart and "Host" not in cart

    clock = files["internal/demo-clock.mm"]
    assert "@interface DemoClockProxy : NSObject <DemoClock, PolyGlueObject>" in clock and "return @protocol(DemoClock);" in clock
    assert "class ObjcClockHost final : public polyglue::objc::Host<Clock> {" in clock
    assert "now() override { return HostCalls::call<ClockMethods::Now>(@selector(nowWithError:)); }" in clock
    assert "{ HostCalls::start<ClockMethods::Tick>(@selector(tick:completion:), std::move(completion), count); }" in clock


def test_every_type_has_its_foundation_type(tmp_path):
    source = """
    enum Fault { Missing = 1 }
    interface Api +cpp { ping(): void; }
    interface Shape { area(): float64; }
    callback Text(value: string): string;
    record Named { on: bool; }
    interface All +cpp {
        times(day: date, noon: time, at: timestamp, wait: duration, id: uuid): duration;
        bytes(raw: bytes, view: DataView, edit: MutableDataView, shared: DataRef): DataRef;
        lists(bits: list<bool>, blocks: array<uint8>, bytes: list<uint8>, faults: list<Fault>, nested: list<list<int32>>, holes: list<optional<string>>): array<uint8>;
        tables(keys: set<Fault>, table: map<string, optional<int32>>): map<int32, Named>;
        results(checked: Result<int32, Fault>, empty: Result<void, string>): Result<Named, Fault>;
        weak(api: WeakRef<Api>, shape: WeakRef<Shape>): Stream<optional<Shape>>;
        maybe(on: optional<bool>, when: optional<duration>, text: optional<Text>, shape: optional<Shape>): optional<Fault>;
        give(): Text;
    }
    """
    header = objc_output(tmp_path, source)["demo-all.h"]

    assert "- (BOOL)times:(NSDateComponents *)day noon:(NSDateComponents *)noon at:(NSDate *)at wait:(NSTimeInterval)wait id:(NSUUID *)idValue result:(NSTimeInterval *)result error:(NSError **)error;" in header
    assert "- (nullable PolyGlueData *)bytes:(NSData *)raw view:(NSData *)view edit:(NSMutableData *)edit shared:(PolyGlueData *)shared error:" in header
    assert "- (nullable NSArray<NSNumber *> *)lists:(NSArray<NSNumber *> *)bits blocks:(NSArray<NSNumber *> *)blocks bytes:(NSArray<NSNumber *> *)bytes faults:(NSArray<NSNumber *> *)faults nested:(NSArray<NSArray<NSNumber *> *> *)nested holes:(NSArray<id> *)holes error:" in header
    assert "- (nullable NSDictionary<NSNumber *, DemoNamed *> *)tables:(NSSet<NSNumber *> *)keys table:(NSDictionary<NSString *, id> *)table error:" in header
    assert "- (nullable PolyGlueResult<DemoNamed *, NSNumber *> *)results:(PolyGlueResult<NSNumber *, NSNumber *> *)checked empty:(PolyGlueResult<NSNull *, NSString *> *)empty error:" in header
    assert "- (nullable PolyGlueStream<id> *)weak:(PolyGlueWeakRef<DemoApi *> *)api shape:(PolyGlueWeakRef<id<DemoShape>> *)shape error:" in header
    assert "- (BOOL)maybe:(nullable NSNumber *)on when:(nullable NSNumber *)when text:(nullable DemoText)text shape:(nullable id<DemoShape>)shape result:(NSNumber *_Nullable *_Nonnull)result error:" in header
    assert "- (nullable DemoText)giveWithError:" in header
    assert all(f"#import <polyglue/objc/{name}.h>" in header for name in ("data", "result", "stream", "weak-ref"))
    assert "@class DemoApi;\n@class DemoNamed;\n@protocol DemoShape;" in header


def test_blocks_state_the_nullability_of_what_they_take_and_give(tmp_path):
    files = objc_output(tmp_path, "record Item { id: int64; } callback Pick(name: optional<string>): optional<Item>; callback Text(value: string): string; callback Brand(name: string): Text; async callback Approve(count: int64): bool; async callback Fetch(url: string): optional<Item>;")

    assert "typedef BOOL (^DemoPick)(NSString *_Nullable name, DemoItem *_Nullable *_Nonnull result, NSError **error)" in files["demo-pick.h"]
    assert "typedef NSString *_Nullable (^DemoText)(NSString *value, NSError **error)" in files["demo-text.h"] and "typedef DemoText _Nullable (^DemoBrand)(" in files["demo-brand.h"]
    assert "typedef void (^DemoApprove)(int64_t count, void (^completion)(BOOL result, NSError *_Nullable error))" in files["demo-approve.h"]
    assert "(DemoItem *_Nullable_result result, NSError *_Nullable error))" in files["demo-fetch.h"]


def test_declared_defaults_give_a_second_initializer(tmp_path):
    source = """
    enum Mode { Slow = 1, Fast = 2 }
    flags Rights { Read = 1, Write = 2 }
    record Settings {
        id: int64; note: optional<string>; mode: Mode = Mode.Fast; rights: Rights = Rights.Write; ratio: float32 = -0.5; on: bool = true; text: string = "a\\"é"; raw: bytes = [1, 255]; wait: duration = "PT1.5S";
        spare: optional<int32> = 3; modes: list<Mode> = [Mode.Slow]; names: list<string> = ["x"]; day: date = "1970-01-02"; none: optional<float64> = null;
    }
    record Every { count: int32 = 1; }
    """
    files = objc_output(tmp_path, source)

    assert "- (instancetype)initWithId:(int64_t)idValue;\n@end" in files["demo-settings.h"]
    assert (
        "return [self initWithId:idValue note:nil mode:DemoModeFast rights:2u ratio:(-0.5f) on:YES "
        'text:@"a\\"é" raw:[NSData dataWithBytes:"\\x01\\xff" length:2] wait:polyglue::objc::Times::duration(std::chrono::nanoseconds(INT64_C(1500000000))) '
        'spare:@(3) modes:@[@(DemoModeSlow)] names:@[@"x"] day:polyglue::objc::Times::date(std::chrono::sys_days(std::chrono::days(INT64_C(1)))) none:nil];'
    ) in files["internal/demo-settings.mm"]
    # With a default for every field, init gives them all.
    assert "NS_UNAVAILABLE" not in files["demo-every.h"] and "- (instancetype)init {\n    return [self initWithCount:1];\n}" in files["internal/demo-every.mm"]


def test_constants_are_globals_of_the_module_and_of_their_interface(tmp_path):
    source = """
    const Lowest: int64 = -9223372036854775808;
    const Greeting: string = "a\\u0000b";
    const Limits: list<int64> = [1];
    const Silence: optional<string> = null;
    interface Theme { const Dark: int32 = 1; const Name: string = "dark"; }
    interface Clock { const Zone: string = "UTC"; now(): int64; }
    """
    files = objc_output(tmp_path, source)
    header = files["demo-constants.h"]

    assert "static const int64_t DemoLowest NS_SWIFT_NAME(lowest) = INT64_MIN;" in header
    assert "FOUNDATION_EXPORT NSString *const DemoGreeting NS_SWIFT_NAME(greeting);\n" in header and "FOUNDATION_EXPORT NSArray<NSNumber *> *const DemoLimits" in header and "FOUNDATION_EXPORT NSString *_Nullable const DemoSilence" in header
    assert files["internal/demo-constants.mm"] == '#import "demo-constants.h"\n\nNSString *const DemoGreeting = @"a\\000b";\nNSArray<NSNumber *> *const DemoLimits = @[@(INT64_C(1))];\nNSString *const DemoSilence = nil;\n'
    # Swift reads the constant of a class as its member, and a protocol has none.
    assert "static const int32_t DemoThemeDark NS_SWIFT_NAME(Theme.dark) = 1;" in files["demo-theme.h"] and "@interface DemoTheme : NSObject\n@end" in files["demo-theme.h"]
    assert files["internal/demo-theme.mm"] == '#import "demo-theme.h"\n\nNSString *const DemoThemeName = @"dark";\n'
    assert "NSString *const DemoClockZone NS_SWIFT_NAME(ClockZone);" in files["demo-clock.h"] and 'NSString *const DemoClockZone = @"UTC";' in files["internal/demo-clock.mm"]


def test_an_interface_that_extends_another_one_is_a_subclass_or_a_refined_protocol(tmp_path):
    files = objc_output(tmp_path, "interface Shape { area(): float64; } interface Square : Shape { side(): float64; } interface Animal +cpp { name(): string; } interface Dog : Animal +cpp { bark(): void; } interface Robot : Shape +cpp { id(): int32; }")

    assert "@protocol DemoSquare <DemoShape>\n- (BOOL)sideWithResult:" in files["demo-square.h"] and '#import "demo-shape.h"' in files["demo-square.h"]
    assert "@interface DemoDog : DemoAnimal\n- (BOOL)barkWithError:" in files["demo-dog.h"] and "nameWithError" not in files["internal/demo-dog.mm"]
    # A class cannot take the methods of a protocol from a base class, so it writes them.
    assert "@interface DemoRobot : NSObject <DemoShape>" in files["demo-robot.h"] and "- (BOOL)areaWithResult:" in files["internal/demo-robot.mm"]
    assert "areaWithResult:" in files["internal/demo-square.mm"] and "area() override" in files["internal/demo-square.mm"]


def test_objective_c_cannot_implement_what_extends_a_class(tmp_path):
    with pytest.raises(SemanticError, match="Interface Square is implemented in Objective-C but inherits Shape, which Objective-C only calls"):
        objc_output(tmp_path, "interface Shape +cpp { area(): float64; } interface Square : Shape { side(): float64; }")


def test_an_instance_of_a_generic_record_has_the_name_and_the_file_of_the_idl(tmp_path):
    files = objc_output(tmp_path, "record User { id: uint64; } record Page<T> { items: list<T>; } specialize Page<User> as UserPage; interface Directory +cpp { users(shared: Page<DataRef>): UserPage; }")

    assert "- (nullable DemoUserPage *)users:(DemoPageDataRef *)shared error:" in files["demo-directory.h"]
    assert "@interface DemoUserPage : NSObject" in files["demo-user-page.h"] and "struct polyglue::objc::Bridged<demo::Page<demo::User>> {" in files["internal/demo-module-types.hpp"]
    assert "#include <objc/internal/demo-module-types.hpp>" in files["internal/demo-directory.mm"] and "#include <polyglue/data-ref.hpp>" in files["internal/demo-module-types.hpp"]


def test_the_cancellable_setting_adds_starts_to_the_classes(tmp_path):
    source = "interface Loader +cpp { static async ping(): int32; async load(size: int32): int32; } interface Task { async run(): int32; }"
    files = objc_output(tmp_path / "on", source, "targets:\n  objc: {cancellable: true}\n")
    plain = objc_output(tmp_path / "off", source)

    assert "- (PolyGlueAsyncCall *)startLoad:(int32_t)size completion:(void (^)(int32_t result, NSError *_Nullable error))completion NS_SWIFT_NAME(startLoad(_:completion:));" in files["demo-loader.h"]
    assert "+ (PolyGlueAsyncCall *)startPingWithCompletion:(void (^)(int32_t result, NSError *_Nullable error))completion NS_SWIFT_NAME(startPing(completion:));" in files["demo-loader.h"]
    assert "    return Function<LoaderMethods::Load>::start(self, size, completion);" in files["internal/demo-loader.mm"] and "startRun" not in files["demo-task.h"]
    assert "start" not in plain["demo-loader.h"] and "async-call.h" not in plain["demo-loader.h"]


@pytest.mark.parametrize(
    ("source", "code", "message"),
    [
        ("interface Finder { find(number: int64): string; find(name: string): int64; }", "NATIVE_UNSUPPORTED", "Overloaded operation find needs @objc.name on every overload"),
        ("interface Runner +cpp { async run(id: int32): int32; async startRun(id: int32): int32; }", "OBJC_NAME_COLLISION", "selector is already used in Runner: startRun:completion:"),
        ("interface Counter { count(): int32; countWithResult(value: int32): void; }", "OBJC_NAME_COLLISION", "selector is already used in Counter: countWithResult:error:"),
        ("interface Counter +cpp { count(): int32; } interface Meter : Counter +cpp { countWithResult(value: int32): void; }", "OBJC_NAME_COLLISION", "selector is already used in Meter: countWithResult:error:"),
        ("interface Counter +cpp { static async count(id: int32): int32; total(): int32; } interface Meter : Counter +cpp { static async startCount(id: int32): int32; }", "OBJC_NAME_COLLISION", "selector is already used in Meter: startCount:completion:"),
        ("interface Greeter +cpp +objc { static create(): int32; greet(): void; }", "NATIVE_UNSUPPORTED", "Remove \\+objc from Greeter or move the static operations"),
    ],
)
def test_two_methods_never_share_a_selector(tmp_path, source, code, message):
    with pytest.raises(SemanticError, match=message) as raised:
        objc_output(tmp_path, source, "targets:\n  objc: {cancellable: true}\n")

    assert raised.value.code == code


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("record Value { hash: uint64; }", "property conflicts"),
        ("record Value { newOwner: uint64; }", "property conflicts"),
        ("record Value { nil: uint64; }", "nil is a macro in Objective-C, so it cannot name the field Value.nil"),
        ("variant Value { Self: int32; }", "property conflicts"),
        ("variant Entry { Tag: int32; }", "property conflicts"),
        ("interface Service { put(id: int32, nil: int32): void; }", "nil is a macro in Objective-C, so it cannot name the parameter nil of Service.put"),
        ("enum Mode { nil = 0 }", "Nil is a macro in Objective-C, so it cannot name Mode.Nil in the C\\+\\+ headers of the module"),
        ("interface Service { subscript(id: int32): int32; }", "Swift imports no Objective-C method named subscript"),
        ("interface Service { copyRecord(): string; }", "callers own the object that a method such as Service.copyRecord returns"),
        ("interface Service { initRecord(): int64; }", "callers own the object that a method such as Service.initRecord returns"),
        ("record Foundation { id: uint64; }", "Swift importer name"),
        ('enum Mode { SelectState = 0 } @c.name("picker") flags ModeSelect { State = 1 }', "symbol is already used: DemoModeSelectState"),
        ("record EntryTag { x: int32; } variant Entry { Count: int32; }", "symbol is already used: DemoEntryTag"),
        ("record ClockProxy { x: int32; } interface Clock { now(): int32; }", "symbol is already used: DemoClockProxy"),
        ("record ThemeDark { value: int32; } interface Theme { const Dark: int32 = 1; }", "symbol is already used: DemoThemeDark"),
    ],
)
def test_a_name_that_objective_c_or_swift_cannot_take_is_refused(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message) as raised:
        objc_output(tmp_path, source)

    assert raised.value.code == "OBJC_NAME_COLLISION" and not (tmp_path / "out").exists()


def test_the_module_and_the_prefix_never_take_the_names_of_apple(tmp_path):
    for name, option, message in (("module", "module: Foundation", "Apple SDK module"), ("prefix", "prefix: NS", "Objective-C type conflicts")):
        with pytest.raises(SemanticError, match=message):
            objc_output(tmp_path / name, "record Data { payload: bytes; }", f"targets:\n  objc: {{{option}}}\n")

    files = objc_output(tmp_path / "free", "record Data { payload: bytes; }", 'targets:\n  objc: {module: Kit, prefix: ""}\n')
    assert files["module.modulemap"].startswith("module Kit {") and "@interface Data : NSObject" in files["demo-data.h"] and "NS_SWIFT_NAME" not in files["demo-data.h"]


def test_members_named_like_other_declarations_stay_distinct(tmp_path):
    files = objc_output(tmp_path, "record Value { owner: int32; storedOwner: int32; storedOwnerValue: int32; } interface Service +cpp { put(error: int32, result: int32, self: int32): int32; }")

    assert "@synthesize owner = storedOwnerValueValue, storedOwner = storedStoredOwner, storedOwnerValue = storedStoredOwnerValue;" in files["internal/demo-value.mm"]
    assert "- (BOOL)put:(int32_t)errorValue result:(int32_t)resultValue self:(int32_t)selfValue result:(int32_t *)result error:(NSError **)error" in files["demo-service.h"]
    assert "call(self, errorValue, resultValue, selfValue, result, error);" in files["internal/demo-service.mm"]


def test_an_interface_with_the_name_of_the_base_class_is_told_apart(tmp_path):
    clock = objc_output(tmp_path, "interface Host { name(): string; } interface Room { host(): Host; }")["internal/demo-room.mm"]

    assert "std::shared_ptr<demo::Host> host() override { return HostCalls::call<" in clock
