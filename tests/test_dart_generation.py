import json

import pytest
from dart_files import dart_files

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SHOP = """
/// What the shop sells.
record Item { id: int64; name: string; size: Size; price: optional<float64>; tags: list<string>; }
enum Size { Small = 0, Large = -5 }
/// The cart of a customer.
interface Cart +cpp {
    static create(): Cart;
    /// Adds an item.
    add(item: Item): int32;
    async checkout(coupon: optional<string>): string;
    watch(changed: Changed): void;
}
callback Changed(item: Item): void;
"""

CART = """import 'package:polyglue_support/bridge.dart';
import 'package:polyglue_support/polyglue_support.dart';

import 'changed.dart';
import 'internal/demo_module.dart';
import 'item.dart';

/// The cart of a customer.
abstract interface class Cart {
    static Cart create() => CartProxy.create();

    /// Adds an item.
    int add(Item item);

    Future<String> checkout(String? coupon);

    void watch(Changed changed);
}

const _create = Method("""

ITEM = """import 'package:polyglue_support/bridge.dart';
import 'package:polyglue_support/data_class.dart';

import 'size.dart';

/// What the shop sells.
final class Item extends DataClass {
    const Item(this.id, this.name, this.size, this.tags, {this.price});

    final BigInt id;
    final String name;
    final Size size;
    final double? price;
    final List<String> tags;

    @override
    List<Object?> get props => [id, name, size, price, tags];
}

final class ItemCodec extends RecordCodec<Item> {
"""

SIZE = """import 'package:polyglue_support/bridge.dart';

enum Size {
    small(0),
    large(-5);

    const Size(this.rawValue);

    final int rawValue;
}

final class SizeCodec extends EnumCodec<Size> {
"""


def test_a_file_holds_one_type_with_its_codec_and_its_proxy(tmp_path):
    files = dart_files(tmp_path, SHOP)

    assert set(files) == {"demo.dart", "src/cart.dart", "src/changed.dart", "src/internal/demo_module.dart", "src/item.dart", "src/size.dart"}
    assert files["src/cart.dart"].startswith(CART)
    assert files["src/item.dart"].startswith(ITEM)
    assert files["src/size.dart"].startswith(SIZE)
    assert "typedef Changed = void Function(Item item);\n\nfinal class ChangedCodec extends CallbackCodec<Changed, void> {\n" in files["src/changed.dart"]


# The package exports the types and the services by name, so an app never sees a codec or a proxy.
def test_the_package_exports_the_support_the_types_and_the_name_of_each_service(tmp_path):
    lines = dart_files(tmp_path, SHOP + "variant Payment { Cash; Card: string; } flags Rights { Read = 1 }")["demo.dart"].splitlines()

    assert lines[0] == "export 'package:polyglue_support/polyglue_support.dart';"
    assert lines[1:] == ["export 'src/cart.dart' show Cart, cartService;", "export 'src/changed.dart' show Changed;", "export 'src/item.dart' show Item;", "export 'src/payment.dart' show Payment, PaymentCard, PaymentCash;", "export 'src/rights.dart';", "export 'src/size.dart' show Size;"]


# The output holds code and the package file. The Dart tools write their own files beside it, which nothing here creates or lists.
def test_the_bundle_lists_its_files_and_the_package_names_the_support(tmp_path):
    dart_files(tmp_path, SHOP, "{package: shop}")
    folder = tmp_path / "out/dart"
    pubspec = (folder / "pubspec.yaml").read_text(encoding="utf-8")
    listed = json.loads((tmp_path / "out/polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]["demo"]["dart"]["files"]

    assert "name: shop\n" in pubspec and "path: ../../generated/support/dart\n" in pubspec
    assert {path.relative_to(tmp_path / "out").as_posix() for path in folder.rglob("*") if path.is_file()} == {name for name in listed if name.startswith("dart/")}


def test_a_method_is_described_once_by_its_function_and_its_codecs(tmp_path):
    cart = dart_files(tmp_path, SHOP)["src/cart.dart"]

    assert "const _create = Method(module, 'demo_cart_create', [], CartCodec());" in cart
    assert "const _add = Method(module, 'demo_cart_add', [ItemCodec()], Codecs.int32);" in cart
    assert "const _checkout = Method(module, 'demo_cart_checkout', [OptionalCodec(Codecs.text)], Codecs.text);" in cart
    assert "const Service<Cart> cartService = CartCodec();" in cart
    assert "    int add(Item item) => _add(this, [item]);" in cart
    assert "    Future<String> checkout(String? coupon) => _checkout.start(this, [coupon]);" in cart
    # Dart only calls this interface, so nothing tells how native code would call a Dart object.
    assert "get methods" not in cart


def test_every_type_has_its_dart_form_and_its_codec(tmp_path):
    source = """
    record Item { id: int32; }
    enum Mode { On = 0 }
    flags Access { Read = 1, Remote = 2147483648 }
    callback Bell(ring: int32): bool;
    callback Ask(page: int32): void;
    interface Shelf +cpp {
        numbers(a: int8, b: uint32, c: uint64, d: float32, e: bool): void;
        times(day: date, clock: time, at: timestamp, took: duration): uuid;
        lists(a: list<Item>, b: array<int32>, c: array<bool>, d: list<uint8>, e: bytes): void;
        keyed(a: set<string>, b: map<int32, Item>): optional<Access>;
        attempt(mode: Mode): Result<Item, string>;
        confirm(): Result<void, string>;
        items(): Stream<Item>;
        buffers(a: DataView, b: MutableDataView, c: DataRef): WeakRef<Shelf>;
        bells(bell: Bell, ask: optional<Ask>): void;
    }
    """
    files = dart_files(tmp_path, source)
    public = internal = files["src/shelf.dart"]

    assert "void numbers(int a, int b, BigInt c, double d, bool e);" in public and "[Codecs.int8, Codecs.uint32, Codecs.uint64, Codecs.float32, Codecs.boolean], Codecs.nothing)" in internal
    assert "String times(DateTime day, Duration clock, DateTime at, Duration took);" in public and "[Codecs.date, Codecs.time, Codecs.timestamp, Codecs.duration], Codecs.uuid)" in internal
    assert "void lists(List<Item> a, Int32List b, List<bool> c, List<int> d, Uint8List e);" in public and "[ListCodec(ItemCodec()), Codecs.int32Array, ListCodec(Codecs.boolean), ListCodec(Codecs.uint8), Codecs.bytes]" in internal
    assert "Access? keyed(Set<String> a, Map<int, Item> b);" in public and "[SetCodec(Codecs.text), MapCodec(Codecs.int32, ItemCodec())], OptionalCodec(FlagsCodec(Access.new)))" in internal
    assert "Result<Item, String> attempt(Mode mode);" in public and "[ModeCodec()], ResultCodec(ItemCodec(), Codecs.text))" in internal
    assert "VoidResult<String> confirm();" in public and "VoidResultCodec(Codecs.text))" in internal
    assert "Stream<Item> items();" in public and "StreamCodec(ItemCodec()))" in internal
    assert "PolyGlueWeakRef<Shelf> buffers(PolyGlueData a, PolyGlueData b, PolyGlueData c);" in public and "[Codecs.view, Codecs.mutableView, Codecs.data], WeakRefCodec(ShelfCodec()))" in internal
    assert "void bells(Bell bell, Ask? ask);" in public and "[BellCodec(), OptionalCodec(AskCodec())]" in internal
    assert "    static const remote = Access(2147483648);" in files["src/access.dart"] and "super(known: 2147483649)" in files["src/access.dart"]


def test_a_file_imports_exactly_what_it_names(tmp_path):
    files = dart_files(tmp_path, "record Item { photo: bytes; } interface Shelf +cpp { static label(): string; put(item: Item): void; } interface Lamp +cpp { glow(): int32; }")

    assert "dart:typed_data" not in files["src/lamp.dart"] and "item.dart" not in files["src/lamp.dart"]
    assert files["src/item.dart"].startswith("import 'dart:typed_data';\n\nimport 'package:polyglue_support/bridge.dart';\nimport 'package:polyglue_support/data_class.dart';\n\nfinal class")
    assert files["src/shelf.dart"].startswith("import 'package:polyglue_support/bridge.dart';\nimport 'package:polyglue_support/polyglue_support.dart';\n\nimport 'internal/demo_module.dart';\nimport 'item.dart';\n\nabstract")


def test_an_interface_that_dart_implements_lists_the_calls_of_its_methods(tmp_path):
    files = dart_files(tmp_path, "interface Lamp +dart { glow(level: int32): int32; } interface Torch : Lamp +dart +cpp { static make(): Torch; async beam(): void; }")
    lamp, torch = files["src/lamp.dart"], files["src/torch.dart"]

    assert "abstract interface class Torch implements Lamp {" in files["src/torch.dart"]
    assert "(_glow, (object, arguments) => object.glow(arguments[0]))," in lamp
    assert "        ...const LampCodec().methods,\n        (_beam, (object, arguments) => object.beam())," in torch
    assert "List<InterfaceCodec<Lamp>> get derived => const [TorchCodec()];" in lamp
    assert "class TorchProxy extends LampProxy implements Torch {" in torch


def test_an_interface_with_only_static_operations_has_no_instances(tmp_path):
    files = dart_files(tmp_path, 'interface Text +cpp { const EMPTY: string = ""; static upper(value: string): string; } interface Zone { const HOME: string = "UTC"; const LIMIT: uint64 = 5; }')

    assert 'abstract final class Text {\n    static const String empty = "";\n\n    static String upper(String value) => TextProxy.upper(value);\n}\n' in files["src/text.dart"]
    assert "abstract final class TextProxy {\n    static String upper(String value) => _upper(null, [value]);\n}\n" in files["src/text.dart"]
    assert "Service" not in "".join(files.values())
    # A group of constants needs no bridge.
    assert files["src/zone.dart"] == 'abstract final class Zone {\n    static const String home = "UTC";\n    static final BigInt limit = BigInt.from(5);\n}\n'


def test_a_module_without_calls_has_no_bridge_to_a_binary(tmp_path):
    assert set(dart_files(tmp_path, "record Point { x: int32; }")) == {"demo.dart", "src/point.dart"}


def test_callbacks_are_function_types_on_both_ways(tmp_path):
    files = dart_files(tmp_path, "interface Shelf +cpp { label(): string; } callback Later(call: Shelf): void; async callback Ask(start: int32, page: int32): optional<string>;")

    assert "typedef Ask = Future<String?> Function(int start, int page);\n" in files["src/ask.dart"]
    ask, later = files["src/ask.dart"], files["src/later.dart"]
    assert "final class AskCodec extends CallbackCodec<Ask, String?> {" in ask and "Codec<String?> get result => const OptionalCodec(Codecs.text);" in ask
    # A parameter cannot hide what the call uses.
    assert "Ask wrap(Ticket ticket) => (startValue, page) => start(ticket, [startValue, page]);" in ask
    assert "Later wrap(Ticket ticket) => (callValue) => call(ticket, [callValue]);" in later and "Codec<void> get result => Codecs.nothing;" in later


def test_defaults_are_constant_where_dart_can_evaluate_them(tmp_path):
    source = """
    enum Mode { On = 0 }
    record Plan {
        code: string;
        note: optional<string> = "a$b";
        names: list<string> = ["x"];
        lasts: duration = "PT1H30M";
        never: duration = "PT0S";
        mode: Mode = Mode.On;
        low: float32 = -0.0;
        maybe: optional<int32> = null;
        limit: uint64 = 18446744073709551615;
        at: optional<timestamp> = "1970-01-01T00:00:00Z";
        sizes: array<int32> = [1, 2];
        wide: list<int64> = [1];
    }
    record Page { size: int32 = 20; }
    """
    files = dart_files(tmp_path, source)
    plan = files["src/plan.dart"]

    assert "    const Page({this.size = 20});" in files["src/page.dart"]
    assert r"""    Plan(this.code, {this.note = "a\$b", this.names = const ["x"], this.lasts = const Duration(seconds: 5400), this.never = Duration.zero, this.mode = Mode.on, this.low = -0.0, this.maybe, BigInt? limit, FieldValue<DateTime?>? at, Int32List? sizes, List<BigInt>? wide})""" in plan
    assert "limit = limit ?? BigInt.parse('18446744073709551615')" in plan and "at = FieldValue.resolve(at, DateTime.utc(1970" in plan
    assert "sizes = sizes ?? Int32List.fromList([1, 2])" in plan and "wide = wide ?? [BigInt.from(1)];" in plan
    # What crossed is a value, also when it is absent, so the default never replaces it.
    assert "at: FieldValue(values[9])" in plan


def test_public_constants_never_change(tmp_path):
    constants = dart_files(tmp_path, 'const NAMES: list<string> = ["a"]; const RAW: bytes = [1]; const WIDE: list<int64> = [1]; const SIZES: array<int32> = [1]; const LARGE: int64 = 9223372036854775807;')["src/constants.dart"]

    assert 'const List<String> names = ["a"];' in constants
    assert "final Uint8List raw = Uint8List.fromList([1]).asUnmodifiableView();" in constants
    assert "final Int32List sizes = Int32List.fromList([1]).asUnmodifiableView();" in constants
    assert "final List<BigInt> wide = List.unmodifiable([BigInt.from(1)]);" in constants
    assert "final BigInt large = BigInt.parse('9223372036854775807');" in constants


def test_a_variant_is_a_sealed_class_with_one_class_per_case(tmp_path):
    files = dart_files(tmp_path, "record Tag { id: int32; } variant Shape { Circle: Tag; Empty; }")

    assert "sealed class Shape extends DataClass {" in files["src/shape.dart"] and "final class ShapeCircle extends Shape {\n    const ShapeCircle(this.value);\n\n    final Tag value;" in files["src/shape.dart"]
    assert "List<Codec?> get cases => const [TagCodec(), null];" in files["src/shape.dart"] and "        _ => const ShapeEmpty()," in files["src/shape.dart"]


def test_an_instance_of_a_generic_record_has_its_specialize_name_or_the_one_of_its_arguments(tmp_path):
    files = dart_files(tmp_path, "record Box<T> { item: T; } specialize Box<string> as TextBox; specialize Box<string> as Label; record Holder { text: Label; boxes: list<Box<int32>>; }")

    assert "final class BoxInt32 extends DataClass {" in files["src/box_int_32.dart"]
    # The first specialize name of the IDL is the name of the class, and any other one is another name for it.
    assert "final class TextBox extends DataClass {" in files["src/text_box.dart"]
    assert files["src/label.dart"] == "import 'text_box.dart';\n\ntypedef Label = TextBox;\n"
    assert "final TextBox text;\n    final List<BoxInt32> boxes;" in files["src/holder.dart"]


def test_validation_writes_nothing(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [main.idl]\n", encoding="utf-8")
    (tmp_path / "main.idl").write_text("record Point { hashCode: int32; }", encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).validate("dart")

    assert raised.value.code == "DART_NAME_COLLISION"
    assert {path.name for path in tmp_path.iterdir()} == {"module.yaml", "main.idl"}
