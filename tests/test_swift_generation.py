import re

import pytest
from swift_output import swift_output

from polyglue.semantic_error import SemanticError

SHOP = """
/// A size of a product.
enum Size { Small = 1, Large = 2 }
flags Rights { None = 0, Read = 1 }
/// One product.
record Item { id: int64; name: string; size: Size; price: optional<float64>; tags: list<string>; }
variant Payment { Cash; Card: string; Amount: float64; }
callback Changed(item: Item): void;
/// The cart of a customer.
interface Cart +cpp { static create(): Cart; add(item: Item): int32; items(): list<Item>; async checkout(coupon: optional<string>): string; watch(changed: Changed): void; keep(@ownership("retained") changed: Changed): void; }
interface Store +swift { load(name: string): optional<Item>; async save(item: Item, done: Changed): void; fill(view: MutableDataView): void; }
"""


def test_a_file_holds_one_type_and_a_bridge_that_no_app_sees(tmp_path):
    files = swift_output(tmp_path, SHOP)

    assert files["Size.swift"] == "/// A size of a product.\npublic enum Size: Int32, Sendable {\n    case small = 1\n    case large = 2\n}\n"
    assert files["Changed.swift"].startswith("import DemoC\nimport PolyGlue\n\npublic typealias Changed = @Sendable (Item) throws -> Void\n\npackage enum ChangedBridge: Bridge.Reference {\n")
    assert files["Item.swift"].startswith("import DemoC\nimport PolyGlue\n\n/// One product.\npublic struct Item: Hashable, Sendable {\n    public var id: Int64\n    public var name: String\n    public var size: Size\n    public var price: Double?\n    public var tags: [String]\n")
    assert "public init(id: Int64, name: String, size: Size, price: Double? = nil, tags: [String]) {" in files["Item.swift"]
    assert files["Payment.swift"].startswith("import DemoC\nimport PolyGlue\n\npublic enum Payment: Hashable, Sendable {\n    case cash\n    case card(String)\n    case amount(Double)\n}\n\npackage enum PaymentBridge: Bridge.Codec {\n")
    assert "public static let none: Self = []\n    public static let read: Self = Self(rawValue: 1)" in files["Rights.swift"]
    # Swift hides a declaration by its access level, so nothing public names a type of the bridge.
    public = [line for name, text in files.items() if name.endswith(".swift") for line in text.splitlines() if re.match(r"\s*(public|open)\b", line)]
    assert public and not [line for line in public if re.search(r"Bridge|Proxy|Codec|polyglue_", line)]
    assert "\nprivate struct CartProxy {\n" in files["Cart.swift"] and "\nprivate final class StoreProxy: NativeObject, Store," in files["Store.swift"]
    assert not [name for name in files if name.startswith("internal/")]


def test_swift_calls_a_class_and_implements_a_protocol(tmp_path):
    files = swift_output(tmp_path, SHOP)
    cart = files["Cart.swift"]
    store = files["Store.swift"]

    assert "/// The cart of a customer.\nopen class Cart: NativeObject, @unchecked Sendable {\n    public static func create() throws -> Cart {\n        try CartProxy.create()\n    }\n" in cart
    assert "public func checkout(coupon: String?) async throws -> String {\n        try await CartProxy(self).checkout(coupon: coupon)\n    }" in cart
    # A closure of a synchronous call ends with it, and one that is kept or that an async call holds escapes.
    assert "func watch(changed: Changed) throws {" in cart and "func keep(changed: @escaping Changed) throws {" in cart
    assert "public protocol Store: AnyObject, Sendable {" in store
    assert "func save(item: Item, done: @escaping Changed) async throws\n" in store and "func fill(view: inout Data) throws\n" in store
    assert "set(" not in files["Cart.swift"] and "public static func set(_ type: (any Store).Type, _ implementation: any Store) throws {" in files["Store.swift"]


def test_the_bridge_names_each_field_and_method_once(tmp_path):
    files = swift_output(tmp_path, SHOP)
    item = files["Item.swift"]
    cart = files["Cart.swift"]
    store = files["Store.swift"]

    assert "try Item(id: value.id, name: Bridge.Text.read(value.name), size: Bridge.Enum<Size>.read(value.size), price: Bridge.Optional<Bridge.Number<Double>>.read(value.price), tags: Bridge.List<Bridge.Text>.read(value.tags))" in item
    assert "try Bridge.call(Bridge.List<ItemBridge>.self) { memory, result, owner, details in demo_cart_items(storedOwner.token, result, owner, details) }" in cart
    assert "withoutActuallyEscaping(changed) { changed in try Bridge.call { memory, details in try demo_cart_watch(storedOwner.token, Bridge.Scoped<ChangedBridge>.write(changed, memory), details) } }" in cart
    assert "StoreBridge.answer(cookie, reply, details, Bridge.Optional<ItemBridge>.self) { object in try object.load(name: Bridge.Text.read(name)) }" in store
    assert "return { try await object.save(item: item, done: done) }" in store
    assert "try Bridge.MutableBytes.edit(view) { view in try object.fill(view: &view) }" in store
    assert files["c/module.modulemap"] == 'module DemoC {\n    umbrella "demo"\n    export *\n}\n'


# Swift compares a NaN with nothing and +0 with -0, so only a type that holds such numbers has a comparison of its own.
def test_only_numbers_that_swift_compares_differently_get_a_comparison(tmp_path):
    source = "enum Fault { Broken = 1 } record Plain { id: int32; } record Wide { value: float32; rows: list<list<float64>>; named: map<string, float64>; outcome: Result<float64, Fault>; empty: Result<void, Fault>; odd: Result<int32, float32>; plain: Plain; ids: set<int32>; } variant Mixed { None; Size: float64; Label: string; } variant Alone { Size: float64; }"
    files = swift_output(tmp_path, source)
    wide = files["Wide.swift"]

    assert "static func ==" not in files["Plain.swift"]
    assert "Bridge.exact(left.value) == Bridge.exact(right.value) && left.rows.map { $0.map(Bridge.exact) } == right.rows.map { $0.map(Bridge.exact) } && left.named.mapValues(Bridge.exact) == right.named.mapValues(Bridge.exact)" in wide
    assert "left.outcome.map(Bridge.exact) ==" in wide and "left.empty.map { true } ==" in wide and "left.odd.mapError(Bridge.exact) ==" in wide
    assert "&& left.plain == right.plain && left.ids == right.ids" in wide
    assert "case (.none, .none): true" in files["Mixed.swift"] and files["Mixed.swift"].count("default: false") == 1


def test_a_result_is_the_one_of_swift_when_its_error_can_be_an_error(tmp_path):
    files = swift_output(tmp_path, "enum Fault { Broken = 1 } enum Other { One = 1 } interface Api { first(): Result<int32, Fault>; second(): Result<void, string>; }")

    assert "func first() throws -> Result<Int32, Fault>\n    func second() throws -> PolyGlueResult<Void, String>" in files["Api.swift"]
    assert "enum Fault: Int32, Error, Sendable" in files["Fault.swift"] and "enum Other: Int32, Sendable" in files["Other.swift"]
    assert "Bridge.Result<Bridge.Number<Int32>, Bridge.Enum<Fault>>" in files["Api.swift"] and "Bridge.ValueResult<Bridge.Nothing, Bridge.Text>" in files["Api.swift"]


def test_values_use_the_types_of_swift_and_foundation(tmp_path):
    source = "interface Api { all(day: date, noon: time, at: timestamp, wait: duration, id: uuid, raw: bytes, block: list<uint8>, flag: bool, keys: set<string>, table: map<string, int64>, shared: DataRef, weak: WeakRef<Api>, view: DataView): Stream<optional<Api>>; }"
    files = swift_output(tmp_path, source)

    assert files["Api.swift"].startswith("import DemoC\nimport Foundation\nimport PolyGlue\n\n")
    assert (
        "func all(day: DateComponents, noon: DateComponents, at: Date, wait: TimeInterval, id: UUID, raw: Data, block: [UInt8], flag: Bool, keys: Set<String>, table: [String: Int64], shared: PolyGlueData, weak: PolyGlueWeakRef<any Api>, view: Data) throws -> AsyncThrowingStream<(any Api)?, any Error>"
        in files["Api.swift"]
    )
    bridge = files["Api.swift"]
    for name in ("Date", "Time", "Timestamp", "Duration", "Uuid", "Bytes", "ByteList", "Bool", "Set<Bridge.Text>", "Map<Bridge.Text, Bridge.Number<Int64>>", "DataRef", "WeakRef<ApiBridge>"):
        assert f"Bridge.{name}.read(" in bridge


def test_defaults_and_constants_are_plain_literals(tmp_path):
    source = (
        'enum Mode { Slow = 1, Fast = 2 } const Limit: int32 = 5; const Title: string = "a\\"b\\n"; '
        "record Settings { scale: float32 = 0.1; zero: float64 = -0.0; mode: Mode = Mode.Fast; on: bool = true; rows: list<int32> = [1, 2]; none: optional<string> = null; raw: bytes = [0, 255]; } "
        'record Times { day: date = "2026-12-24"; noon: time = "12:30:01.5"; at: timestamp = "2001-01-01T00:00:01Z"; wait: duration = "PT1.5S"; } interface Theme { const Dark: int32 = 3; }'
    )
    files = swift_output(tmp_path, source)

    assert "public let limit: Int32 = 5\n" in files["Constants.swift"]
    settings = files["Settings.swift"]
    assert "scale: Float = 0.1, zero: Double = -0.0, mode: Mode = Mode.fast, on: Bool = true, rows: [Int32] = [1, 2], none: String? = nil, raw: Data = Data([0x00, 0xff])" in settings
    times = files["Times.swift"]
    assert "DateComponents(year: 2026, month: 12, day: 24)" in times and "DateComponents(hour: 12, minute: 30, second: 1, nanosecond: 500000000)" in times
    assert "Date(timeIntervalSinceReferenceDate: 1.0)" in times and "wait: TimeInterval = 1.5" in times
    assert files["Theme.swift"] == "public enum Theme {\n    public static let dark: Int32 = 3\n}\n"


def test_static_methods_of_a_protocol_have_an_enum_beside_it(tmp_path):
    files = swift_output(tmp_path, "interface Clock +cpp +swift { const Zone: int32 = 1; static create(): Clock; static other(): Clock; now(): int64; } interface Tools +cpp { static async run(count: int32): int32; static stop(): void; }")

    assert "public enum ClockStatics {\n    public static let zone: Int32 = 1\n\n    public static func create() throws -> any Clock {" in files["Clock.swift"]
    assert "public enum Tools {\n    public static func run(count: Int32) async throws -> Int32 {\n        try await ToolsProxy.run(count: count)" in files["Tools.swift"]
    assert "enum ToolsProxy {" in files["Tools.swift"] and "ToolsBridge" not in files["Tools.swift"]


def test_overloads_and_labels_keep_the_names_of_the_idl(tmp_path):
    files = swift_output(tmp_path, 'interface Keys +cpp { find(id: int32): string; find(name: string): int32; @swift.name("put(_:into:)") put(value: int32, self: string): void; swap(memory: int32, details: int32): void; }')

    assert "public func find(id: Int32) throws -> String {" in files["Keys.swift"] and "public func find(name: String) throws -> Int32 {" in files["Keys.swift"]
    assert "public func put(_ value: Int32, into: String) throws {" in files["Keys.swift"]
    # A parameter with the name of a local of the bridge keeps its label.
    assert "func swap(memory memoryValue: Int32, details detailsValue: Int32) throws {" in files["Keys.swift"]


def test_an_interface_that_extends_another_one_crosses_as_the_most_derived(tmp_path):
    files = swift_output(tmp_path, "interface Shape { area(): float64; } interface Square : Shape { side(): float64; } interface Tile : Square { color(): string; } interface Animal +cpp { name(): string; } interface Dog : Animal +cpp { bark(): void; } interface Robot : Shape +cpp { id(): int32; }")

    assert "public protocol Square: Shape, DerivedInterface {\n    func side() throws -> Double\n}\n" in files["Square.swift"]
    assert "open class Dog: Animal, @unchecked Sendable {" in files["Dog.swift"] and "public func name(" not in files["Dog.swift"]
    # A class cannot take the methods of a protocol from a base class, so it declares them.
    assert "open class Robot: NativeObject, Shape, @unchecked Sendable {" in files["Robot.swift"] and "public func area() throws -> Double {" in files["Robot.swift"]
    assert "[TileBridge.self, RobotBridge.self, SquareBridge.self]" in files["Shape.swift"]
    assert "ShapeBridge.self" in files["Square.swift"] and "demo_square_key()" in files["Square.swift"]
    assert "public static func cast(_ object: any Shape, to type: (any Tile).Type) throws -> (any Tile)? {" in files["Tile.swift"]


def test_a_generic_instance_is_a_struct_with_the_name_of_the_idl(tmp_path):
    kinds = {"BoxBool": "bool", "BoxOptionalString": "optional<string>", "BoxListBytes": "list<bytes>", "BoxSize": "Size", "BoxBoxInt32": "Box<int32>", "Count": "int32"}
    fields = " ".join(f"field{index}: Box<{argument}>;" for index, argument in enumerate(kinds.values()))
    files = swift_output(tmp_path, f"enum Size {{ Small = 1 }} interface Api {{ ping(): void; }} record Box<T> {{ value: T; }} record All {{ {fields} }} specialize Box<int32> as Count; specialize Box<int32> as Total;")

    assert {f"{name}.swift" for name in kinds} <= files.keys() and "BoxInt32.swift" not in files
    # The first name an instance gets is its own, and another one is an alias.
    assert "public struct Count: Hashable, Sendable {" in files["Count.swift"] and files["Total.swift"] == "public typealias Total = Count\n"
    assert "public var field0: BoxBool\n" in files["All.swift"]


@pytest.mark.parametrize(
    "source",
    [
        "record Any { id: int32; }",
        "record Item { id: int32; } record ItemBridge { id: int32; }",
        "interface Item { a(): void; } record ItemProxy { id: int32; }",
        "record Page<T> { item: T; } record PageInt32 { id: int32; } record Use { page: Page<int32>; }",
        "record Item { hashValue: int32; }",
        'record Item { id: int32; } @swift.name("ITEM") record Other { id: int32; }',
        "interface Base +cpp { const Limit: int32 = 1; a(): void; } interface Next : Base +cpp { const Limit: int32 = 2; b(): void; }",
    ],
)
def test_a_name_that_swift_needs_for_itself_is_refused(tmp_path, source):
    with pytest.raises(SemanticError) as caught:
        swift_output(tmp_path, source)

    assert caught.value.code in {"SWIFT_NAME_COLLISION", "NATIVE_NAME", "OUTPUT_INVENTORY"}


def test_swift_cannot_implement_an_interface_whose_base_it_only_calls(tmp_path):
    with pytest.raises(SemanticError, match="Swift implements Next but only calls its base Base"):
        swift_output(tmp_path, "interface Base +cpp { a(): void; } interface Next : Base +swift { b(): void; }")


def test_a_name_of_a_library_is_qualified_only_where_the_idl_hides_it(tmp_path):
    files = swift_output(tmp_path, "record String { text: string; count: int32; } record Bridge { raw: bytes; } record Data { raw: bytes; }")

    assert "public var text: Swift.String\n    public var count: Int32\n" in files["String.swift"]
    assert "public var raw: Foundation.Data" in files["Data.swift"]
    assert all("PolyGlue.Bridge.Codec" in files[f"{name}.swift"] for name in ("String", "Bridge", "Data"))


def test_the_classes_named_in_the_idl_are_created_in_files_of_the_app(tmp_path):
    files = swift_output(tmp_path, '@swift.implementation("AppStore") interface Store +swift { load(): int32; } @swift.implementation("Bar") @swift.main_actor interface Status +swift { show(): void; }')
    created = files["implementations/demo-implementations.swift"]

    assert 'ServiceRegistry.create("demo.Store", "AppStore", details) {\n        try ServiceRegistry.set((any Store).self, AppStore())' in created
    assert "MainActor.assumeIsolated { Bar() }" in created
    declared = files["implementations/demo-implementations.c"]
    assert 'polyglue_service_declare_function(polyglue_service("demo.Store"), POLYGLUE_SERVICE_LANGUAGE_SWIFT, polyglue_text("AppStore"), demo_store_create_swift, NULL, NULL);' in declared
    assert "demo_status_create_swift, demo_on_main_thread, NULL);" in declared


# Swift checks the closure behind the name of a callback, so a file that only names the callback imports what the closure uses.
def test_a_file_that_names_a_callback_imports_the_modules_of_its_closure(tmp_path):
    files = swift_output(tmp_path, "callback Tint(photo: MutableDataView): bool; callback Retouch(tint: Tint): void; interface Darkroom +cpp { tint(tint: Tint): string; } interface Studio +cpp { retouch(done: Retouch): void; } interface Shelf +cpp { size(): int32; }")

    assert "import Foundation\n" in files["Darkroom.swift"] and "import Foundation\n" in files["Studio.swift"]
    assert "import Foundation\n" not in files["Shelf.swift"]
