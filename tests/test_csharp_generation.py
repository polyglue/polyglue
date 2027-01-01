import re
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.csharp_profile import CsharpProfile
from polyglue.semantic_error import SemanticError

EXAMPLES = Path(__file__).resolve().parents[1] / "examples"


def project(path: Path, source: str, settings: str = "{}") -> Path:
    path.mkdir()
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  csharp: {settings}\n", encoding="utf-8")
    return config


# The C# files of a module by their name below its folder, without the header every file starts with and the indentation of a file with two namespaces.
def generated(config: Path, output: Path) -> dict[str, str]:
    Compiler.from_file(config).generate("csharp", output)
    folder = output / "csharp"
    files = {path.relative_to(folder).as_posix(): path.read_text(encoding="utf-8").split("#nullable enable\n", 1)[1].lstrip("\n") for path in folder.rglob("*.cs")}
    return {name: re.sub(r"(?m)^ {4}", "", text) if re.search(r"(?m)^namespace [\w.]+$", text) else text for name, text in files.items()}


def demo(path: Path, source: str) -> dict[str, str]:
    return generated(project(path / "demo", source), path / "out")


SHOP = """
/// A size of a product.
enum Size { Small = 1, Large = 2 }

/// One product of the cart.
record Item { id: int64; name: string; size: Size; price: optional<float64>; tags: list<string>; }

/// Called when the cart changes.
callback Changed(item: Item): void;

/// The cart of a customer.
interface Cart +cpp {
    static create(): Cart;
    /// Adds an item and returns the new count.
    add(item: Item): int32;
    items(): list<Item>;
    find(name: string): optional<Item>;
    async checkout(coupon: optional<string>): string;
    watch(changed: Changed): void;
}
"""

CART = """using System;
using System.Collections.Generic;
using System.Threading;
using System.Threading.Tasks;
using Demo.Internal;
using PolyGlue.Internal;

namespace Demo
{
/// <summary>The cart of a customer.</summary>
public interface Cart : IDisposable
{
    static Cart Create() => CartProxy.Create();

    /// <summary>Adds an item and returns the new count.</summary>
    int Add(Item item);
    IReadOnlyList<Item> Items();
    Item? Find(string name);
    Task<string> CheckoutAsync(string? coupon, CancellationToken cancellationToken = default);
    void Watch(Changed changed);
}
}

namespace Demo.Internal
{
internal class CartProxy(Ticket ticket) : Proxy(ticket), Cart
{
"""


# A file holds a type in the namespace of the module, and what connects it to native code in the internal one, which no app imports.
def test_a_file_holds_one_type_and_a_bridge_that_no_app_sees(tmp_path):
    files = demo(tmp_path, SHOP)

    assert "namespace Demo\n{\n/// <summary>One product of the cart.</summary>\npublic sealed record Item(long Id, string Name, Size Size, double? Price, IReadOnlyList<string> Tags)\n{\n    public bool Equals(Item? other) =>" in files["Item.cs"]
    assert files["Size.cs"] == "namespace Demo;\n\n/// <summary>A size of a product.</summary>\npublic enum Size\n{\n    Small = 1,\n    Large = 2,\n}\n"
    assert "namespace Demo\n{\n/// <summary>Called when the cart changes.</summary>\npublic delegate void Changed(Item item);\n}\n\nnamespace Demo.Internal\n{\ninternal static class ChangedBridge\n" in files["Changed.cs"]
    assert files["Cart.cs"].startswith(CART)
    assert set(files) == {"Item.cs", "Size.cs", "Changed.cs", "Cart.cs", "Internal/DemoModule.cs"}
    assert not [line for text in files.values() for line in text.splitlines() if re.match(r"public .*(Bridge|Proxy|Host)\\b", line)]


def test_each_call_is_one_statement_over_the_wire_bridge(tmp_path):
    files = demo(tmp_path, SHOP)
    proxy, item, changed = files["Cart.cs"], files["Item.cs"], files["Changed.cs"]
    wire = (tmp_path / "out/bridge/wire/demo/Cart.cpp").read_text(encoding="utf-8")

    assert 'public int Add(Item item) => base.Invoke("demo_cart_add_wire", writer => writer.Write(item), reader => reader.ReadInt32());' in proxy
    assert 'public Task<string> CheckoutAsync(string? coupon, CancellationToken cancellationToken = default) => base.Start("demo_cart_checkout_wire", writer => writer.WriteOptional(coupon, writer.Write), reader => reader.ReadString(), cancellationToken);' in proxy
    assert 'internal static Cart Create() => Call.Invoke("demo_cart_create_wire", null, reader => reader.ReadObject<Cart>());' in proxy
    assert "new(reader.ReadInt64(), reader.ReadString(), reader.ReadEnum<Size>(), reader.ReadNullable(reader.ReadDouble), reader.ReadList(reader.ReadString));" in item
    assert 'private static Changed Open(Ticket ticket) => item => Call.Invoke("demo_changed_wire_call", writer => writer.Write(item), ticket);' in changed
    assert set(re.findall(r'"(\w+_wire)"', proxy)) == set(re.findall(r"(\w+_wire)\(polyglue::abi::WireCall\*", wire))


# C# and the C++ bridge of one generation compare the same digest before the first call.
def test_the_module_registers_what_the_first_call_needs(tmp_path):
    files = demo(tmp_path, '@csharp.implementation("Shop.App.Desk") interface Counter +csharp { count(): int32; } interface Base +cpp +csharp { name(): string; } interface Derived : Base +cpp { open(): void; }')
    module = files["Internal/DemoModule.cs"]
    contract = (tmp_path / "out/bridge/wire/demo.cpp").read_text(encoding="utf-8")
    digest = re.search(r'Contracts.Add\("demo_wire_contract", "(\w{64})"\)', module)

    assert digest is not None and digest.group(1) in contract
    assert 'Interface<Counter>.Type = new("demo_counter", ticket => new CounterProxy(ticket), CounterHost.Call);' in module
    assert 'Interface<Derived>.Type = new("demo_derived", ticket => new DerivedProxy(ticket));' in module and "Interface<Base>.Extend<Derived>(1);" in module
    assert 'Creators.Add("demo.Counter", () => ServiceRegistry.Set<Counter>(new global::Shop.App.Desk()));' in module
    assert "public interface Derived : Base, IDisposable" in files["Derived.cs"] and "public interface Base\n" in files["Base.cs"]
    assert "internal class DerivedProxy(Ticket ticket) : BaseProxy(ticket), Derived" in files["Derived.cs"]


# The numbers of the methods are the ones of the wire bridge, with the inherited methods first.
def test_a_host_answers_every_method_by_the_number_of_the_bridge(tmp_path):
    source = "record Slip { data: DataRef; } interface Base +csharp { name(): string; } interface Till : Base +csharp { mark(bytes: MutableDataView, image: DataView): void; ping(): void; async close(slip: Slip): void; async count(): int32; ticks(count: int32): Stream<int32>; }"
    host = demo(tmp_path, source)["Till.cs"]
    wire = (tmp_path / "out/bridge/wire/demo/Till.cpp").read_text(encoding="utf-8")

    assert "case 0:\n                request.Return(target.Name(), (writer, value) => writer.Write(value));" in host
    assert "case 1:\n                target.Mark(reader.ReadView(true), reader.ReadView(false));" in host and "case 2:\n                target.Ping();" in host
    assert "case 3:\n                request.Follow(target.CloseAsync(reader.ReadSlip(), request.Cancellation()));" in host
    assert "case 4:\n                request.Follow(target.CountAsync(request.Cancellation()), (writer, value) => writer.Write(value));" in host
    assert "case 5:\n                request.Return(target.Ticks(reader.ReadInt32()), (writer, value) => writer.WriteStream(value, (writer, item) => writer.Write(item)));" in host
    assert [int(number) for number in re.findall(r"HostCalls::(?:call|start)<bridge::\w+::\w+>\((\d)", wire)] == list(range(6))


def test_every_kind_of_value_is_read_and_written_by_its_type(tmp_path):
    source = """
enum Why { Lost = 1 }
flags Marks { Starred = 1, Locked = 4 }
record Tag { name: string; }
interface Probe +cpp { read(): string; }
callback Check(count: int32): bool;
record Sample {
    flag: bool; tiny: uint8; small: int16; wide: uint64; single: float32;
    day: date; clock: time; posted: timestamp; grace: duration; id: uuid;
    data: bytes; image: DataRef; probe: Probe; watched: WeakRef<Probe>; check: Check; marks: Marks;
    numbers: array<int32>; whys: list<Why>; tags: set<string>; rooms: map<string, list<optional<string>>>;
    outcome: Result<void, Why>; found: Result<Tag, string>; spare: optional<Tag>; nested: list<list<Tag>>;
}
interface Desk +cpp { items(): Stream<Tag>; invert(image: MutableDataView): void; }
"""
    files = demo(tmp_path, source)
    bridge, desk = files["Sample.cs"], files["Desk.cs"]

    for name in ("Boolean", "Byte", "Int16", "UInt64", "Single", "DateOnly", "TimeOnly", "DateTimeOffset", "TimeSpan", "Guid", "Bytes", "Data"):
        assert f"reader.Read{name}()" in bridge

    assert "reader.ReadObject<Probe>(), reader.ReadWeakRef<Probe>(), reader.ReadCheck(), reader.ReadEnum<Marks>(), reader.ReadArray<int>(), reader.ReadArray<Why>()" in bridge
    assert "reader.ReadSet(reader.ReadString), reader.ReadMap(reader.ReadString, () => reader.ReadList(() => reader.ReadOptional(reader.ReadString)))" in bridge
    assert "reader.ReadResult(reader.ReadNothing, reader.ReadEnum<Why>), reader.ReadResult(reader.ReadTag, reader.ReadString), reader.ReadOptional(reader.ReadTag), reader.ReadList(() => reader.ReadList(reader.ReadTag))" in bridge
    assert "writer.WriteMap(value.Rooms, writer.Write, item => writer.WriteList(item, item => writer.WriteOptional(item, writer.Write)));" in bridge
    assert "writer.WriteResult(value.Outcome, writer.WriteNothing, writer.Write);" in bridge and "writer.WriteObject(value.Probe);" in bridge
    assert "writer.WriteSet(value.Tags, writer.Write);" in bridge and "writer.WriteArray(value.Numbers);" in bridge
    assert "[Flags]\npublic enum Marks : uint" in files["Marks.cs"]
    assert "PolyGlueResult<ValueTuple, Why> Outcome, PolyGlueResult<Tag, string> Found" in files["Sample.cs"]
    assert "IAsyncEnumerable<Tag> Items();" in desk and "void Invert(PolyGlueData image);" in desk
    assert "reader => reader.ReadStream(reader => reader.ReadTag())" in desk and "writer => writer.WriteView(image, true)" in desk


def test_a_variant_is_a_closed_family_of_records(tmp_path):
    files = demo(tmp_path, "record Circle { r: int32; } variant Shape { Circle: Circle; Level: float64; Off; }")
    cases = "    public sealed record Circle(global::Demo.Circle Value) : Shape;\n    public sealed record Level(double Value) : Shape\n    {\n        public bool Equals(Level? other) => other is not null && Structural.Same(Value, other.Value);\n        public override int GetHashCode() => HashCode.Combine(Structural.Hash(Value));\n    }\n    public sealed record Off : Shape;\n"

    assert f"public abstract record Shape\n{{\n    private Shape()\n    {{\n    }}\n\n{cases}}}\n" in files["Shape.cs"]
    assert "0 => new Shape.Circle(reader.ReadCircle())," in files["Shape.cs"] and "case Shape.Off:\n                writer.Write(2U);\n                break;" in files["Shape.cs"]


# A default stays with its parameter when C# takes it there, and otherwise a shorter constructor passes it on.
def test_defaults_of_a_record(tmp_path):
    source = """
enum Kind { In = 0, Out = 1 }
record Plain { name: string; count: int64 = 5; note: optional<string> = null; kind: optional<Kind> = Kind.Out; way: Kind = Kind.In; }
record Same { kind: Kind = Kind.Out; }
record Mixed { size: int32 = 3; name: string; day: date = "2028-02-29"; at: timestamp = "1970-01-01T00:00:00Z"; clock: time = "09:30:00"; lasts: duration = "PT1S"; data: bytes = [0, 255]; tags: list<string> = ["a"]; }
"""
    files = demo(tmp_path, source)

    # The property Kind has another type than the enum it hides, so the default names the enum in full.
    assert "public sealed record Plain(string Name, long Count = 5L, string? Note = null, Kind? Kind = global::Demo.Kind.Out, Kind Way = global::Demo.Kind.In);" in files["Plain.cs"]
    assert "public sealed record Same(Kind Kind = Kind.Out);" in files["Same.cs"]
    assert "public sealed record Mixed(int Size, string Name, DateOnly Day, DateTimeOffset At, TimeOnly Clock, TimeSpan Lasts, byte[] Data, IReadOnlyList<string> Tags)" in files["Mixed.cs"]
    assert 'public Mixed(string name) : this(3, name, new DateOnly(2028, 2, 29), new DateTimeOffset(621355968000000000L, TimeSpan.Zero), new TimeOnly(342000000000L), new TimeSpan(10000000L), [0, 255], ["a"])' in files["Mixed.cs"]


def test_constants_keep_exact_values(tmp_path):
    source = """
enum Kind { In = 0 }
const Enabled: bool = true;
const Disabled: bool = false;
const Smallest: int8 = -128;
const Few: int16 = -5;
const Mask: uint32 = 4294967295;
const Large: uint64 = 18446744073709551615;
const Offset: int64 = -7;
const Ratio: float64 = -0.0;
const Tenth: float32 = 0.1;
const Greeting: string = "Olá";
const DefaultKind: Kind = Kind.In;
const NoLimit: optional<int16> = null;
const Currencies: list<string> = ["BRL", "EUR"];
const Seed: bytes = [80, 255];
const Weights: array<uint8> = [1, 255];
interface Theme { const Dark: int32 = 1; }
interface Desk +cpp { const Max: int32 = 5; open(): void; }
interface Lamp : Desk +cpp { const Max: int32 = 6; shine(): void; }
"""
    files = demo(tmp_path, source)
    lines = (
        "const bool Enabled = true;",
        "const bool Disabled = false;",
        "const sbyte Smallest = sbyte.MinValue;",
        "const short Few = -5;",
        "const uint Mask = 4294967295U;",
        "const ulong Large = 18446744073709551615UL;",
        "const long Offset = -7L;",
        "const double Ratio = -0.0;",
        "const float Tenth = 0.1f;",
        'const string Greeting = "Ol\\u00e1";',
        "const Kind DefaultKind = Kind.In;",
        "static readonly short? NoLimit = null;",
        'static readonly IReadOnlyList<string> Currencies = ["BRL", "EUR"];',
        "static ReadOnlySpan<byte> Seed => [80, 255];",
        "static ReadOnlySpan<byte> Weights => [1, 255];",
    )

    assert [line for line in lines if f"    public {line}\n" not in files["DemoConstants.cs"]] == []
    assert "public static class Theme\n{\n    public const int Dark = 1;\n}" in files["Theme.cs"] and "ThemeProxy" not in files["Theme.cs"]
    assert "\n    const int Max = 5;" in files["Desk.cs"] and "\n    new const int Max = 6;" in files["Lamp.cs"]


@pytest.mark.parametrize(("bits", "width", "text"), [(0x7FF8000000000000, 64, "double.NaN"), (0x7FF0000000000000, 64, "double.PositiveInfinity"), (0xFF800000, 32, "float.NegativeInfinity"), (0x4008000000000000, 64, "3.0"), (0x7E37E43C8800759C, 64, "1e+300"), (0x3F800000, 32, "1f"), (0x7F7FFFFF, 32, "3.4028235e+38f")])
def test_a_float_is_the_shortest_number_that_reads_back(bits, width, text):
    assert CsharpProfile.float_value(bits, width) == text


def test_names_take_their_csharp_annotation(tmp_path):
    source = '@csharp.name("Shelf") record Box { @csharp.name("Size") count: int32; } enum Feeling { @csharp.name("Glad") Happy = 0 } @csharp.name("Meter") interface Gauge +cpp { @csharp.name("Measure") static plot(@csharp.name("amount") count: int32, box: Box, feeling: Feeling): Box; }'
    files = demo(tmp_path, source)

    assert "public sealed record Shelf(int Size);" in files["Shelf.cs"] and "Glad = 0," in files["Feeling.cs"]
    assert "public static class Meter\n{\n    public static Shelf Measure(int amount, Shelf box, Feeling feeling) => MeterProxy.Measure(amount, box, feeling);\n}" in files["Meter.cs"]
    assert 'internal static Shelf Measure(int amount, Shelf box, Feeling feeling) => Call.Invoke("demo_gauge_plot_wire", writer => { writer.Write(amount); writer.Write(box); writer.Write(feeling); }, reader => reader.ReadShelf());' in files["Meter.cs"]


# A type of the IDL can have the name of a type of .NET or of the support, and a parameter the name of a lambda parameter.
def test_names_never_change_what_generated_code_means(tmp_path):
    source = """
enum Status { Active = 0, @csharp.name("new") Fresh = 1 }
record Task { @csharp.name("id") key: string; status: optional<Status> = Status.Active; }
@csharp.name("event") record Happening { name: string; }
callback Reader(ticket: string): Task;
record Guid { id: uuid; }
interface Store +cpp {
    static pick(first: optional<string>, writer: string, happening: Happening): Status;
    async load(cancellationToken: string, reader: Reader): string;
    wrap(@csharp.name("class") kind: string): string;
    call(): Status;
    guid(): list<Guid>;
}
"""
    files = demo(tmp_path, source)
    store = files["Store.cs"]

    assert "@new = 1," in files["Status.cs"] and "public sealed record @event(string Name);" in files["event.cs"]
    assert "global::System.Threading.Tasks.Task<string> LoadAsync(string cancellationToken, Reader reader, CancellationToken cancellationTokenValue = default);" in store and "string Wrap(string @class);" in store
    assert "static Status Pick(string? first, string writer, @event happening) => StoreProxy.Pick(first, writer, happening);" in store
    assert "=> global::PolyGlue.Internal.Call.Invoke(" in store
    assert "writerValue => { writerValue.WriteOptional(first, writerValue.Write); writerValue.Write(writer); writerValue.Write(happening); }" in store
    assert "readerValue => readerValue.ReadString(), cancellationTokenValue);" in store
    assert "reader.ReadList(() => global::Demo.Internal.GuidBridge.ReadGuid(reader))" in store and "record Guid(global::System.Guid Id);" in files["Guid.cs"]
    assert "this global::PolyGlue.Internal.Reader reader" in files["Reader.cs"]
    assert 'private static Reader Open(Ticket ticketValue) => ticket => Call.Invoke("demo_reader_wire_call", writer => writer.Write(ticket), reader => reader.ReadTask(), ticketValue);' in files["Reader.cs"]


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("interface Tool +cpp { name(): string; } interface Brush : Tool +cpp +csharp { paint(): string; }", "C# can implement Brush only when it can also implement every interface it inherits"),
        ("record Page<T> { items: list<T>; } specialize Page<int32> as Counts; specialize Page<int32> as Totals;", "C# names a generic instance after its specialize name, so Totals and Counts"),
    ],
)
def test_csharp_rejects_what_it_cannot_generate(tmp_path, source, message):
    with pytest.raises(SemanticError) as error:
        demo(tmp_path, source)

    assert error.value.code == "NATIVE_UNSUPPORTED" and message in str(error.value)


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("record Demo { name: string; }", "matches a segment of the namespace Demo.Internal"),
        ("record Internal { name: string; }", "matches a segment of the namespace Demo.Internal"),
        ("record DemoConstants { name: string; } const Max: int32 = 1;", "C# type name DemoConstants collides"),
        ("record Item { item: string; }", "C# member Item.Item collides"),
        ("variant Shape { deconstruct: int32; Empty; }", "C# member Shape.Deconstruct collides"),
        ("record Repo { clone: string; }", "C# member Repo.Clone collides"),
        ("variant Reading { Value: string; Nothing; }", "C# member Reading.Value collides"),
        ("interface Job +cpp { dispose(): void; }", "C# method Job.Dispose collides"),
        ("interface Colors { const ToString: int32 = 1; }", "C# constant Colors.ToString collides"),
        ("interface Finder +cpp { find(name: string): int32; find(name: optional<string>): int32; }", "C# overloads of Finder.Find have the same parameter types"),
        ("interface Finder { find(names: list<string>): int32; } interface Seeker : Finder { find(names: list<optional<string>>): int32; }", "C# overloads of Seeker.Find have the same parameter types"),
    ],
)
def test_csharp_rejects_colliding_names(tmp_path, source, message):
    with pytest.raises(SemanticError) as error:
        demo(tmp_path, source)

    assert error.value.code == "CSHARP_NAME_COLLISION" and message in str(error.value)


def importing(path: Path, source: str, namespace: str) -> Path:
    shared = path / "shared"
    shared.mkdir(parents=True)
    (shared / "shared.idl").write_text("enum Side { Left = 0, Right = 1 }\nrecord Point { x: int32; side: Side; }\ninterface Lamp +cpp +csharp { on(): bool; }\n", encoding="utf-8")
    (shared / "module.yaml").write_text("module: {name: shared}\nsources: [shared.idl]\ntargets:\n  csharp: {namespace: Geometry}\n", encoding="utf-8")
    user = path / "user"
    user.mkdir()
    (user / "user.idl").write_text(source, encoding="utf-8")
    (user / "module.yaml").write_text(f"module: {{name: user}}\nsources: [user.idl]\ndependencies:\n  shared: {{path: ../shared/module.yaml}}\ntargets:\n  csharp: {{namespace: {namespace}}}\n", encoding="utf-8")
    return user / "module.yaml"


# A type of another module has an import of its own, and the functions that read it come with its internal namespace.
def test_a_module_imports_the_types_of_its_dependency(tmp_path):
    source = "import shared.{Point, Side, Lamp};\nrecord Line { start: Point; sides: list<Side>; first: optional<Side> = Side.Left; }\ninterface Spot : Lamp +cpp +csharp { dim(): void; }\n"
    files = generated(importing(tmp_path, source, "Drawing"), tmp_path / "out")

    assert "using Point = Geometry.Point;\nusing Side = Geometry.Side;\n" in files["Line.cs"] and "record Line(Point Start, Side[] Sides, Side? First = Side.Left)\n{\n" in files["Line.cs"]
    assert "using Geometry.Internal;" in files["Line.cs"] and "reader.ReadPoint()" in files["Line.cs"]
    assert "public interface Spot : Lamp" in files["Spot.cs"] and "using LampProxy = Geometry.Internal.LampProxy;" in files["Spot.cs"]


# The full name keeps a type of the importing module apart from an imported one with the same name.
def test_a_module_keeps_its_type_apart_from_an_imported_one(tmp_path):
    files = generated(importing(tmp_path, "import shared.Point as Spot;\nrecord Point { spot: Spot; }\n", "Drawing"), tmp_path / "out")

    assert "public sealed record Point(global::Geometry.Point Spot);" in files["Point.cs"]
    assert "global::Geometry.Internal.PointBridge.ReadPoint(reader)" in files["Point.cs"]


def test_csharp_rejects_the_namespace_of_a_module_it_imports(tmp_path):
    with pytest.raises(SemanticError, match="uses the C# namespace Geometry of a module it imports"):
        generated(importing(tmp_path, "import shared.Point;\nrecord Line { start: Point; }\n", "Geometry"), tmp_path / "out")


def test_csharp_rejects_an_invalid_namespace(tmp_path):
    with pytest.raises(SemanticError) as namespace:
        generated(project(tmp_path / "bad", "record Point { x: int32; }", "{namespace: app.lower}"), tmp_path / "bad-out")

    assert namespace.value.code == "CONFIG_VALUE"


# Only a field whose own equality breaks the rule of PolyGlue is compared by the support, and a record that holds a live object keeps the equality of its compiler.
def test_records_compare_by_content(tmp_path):
    source = """
enum Fault { Lost = 0 }
record Plain { name: string; size: optional<int32>; outcome: Result<int32, Fault>; }
record Sample { name: string; @csharp.name("other") rest: optional<float32>; data: bytes; tags: set<string>; rooms: map<string, list<float64>>; outcome: Result<void, bytes>; found: Result<string, bytes>; e: int8; f: int8; g: int8; h: int8; }
interface Probe +cpp { read(): Sample; }
record Held { data: bytes; probe: Probe; }
"""
    files = demo(tmp_path, source)
    sample = files["Sample.cs"]

    assert "Equals(" not in files["Plain.cs"] + files["Held.cs"]
    assert "other is not null && Name == other.Name && Structural.Same(this.other, other.other) && Structural.Same(Data, other.Data) && Structural.Same(Tags, other.Tags) && Structural.Same(Rooms, other.Rooms, (left, right) => Structural.Same(left, right, Structural.Same))" in sample
    assert "Structural.Same(Outcome, other.Outcome, (left, right) => true, Structural.Same) && Structural.Same(Found, other.Found, (left, right) => left == right, Structural.Same)" in sample
    assert "Structural.Hash(Found, item => item.GetHashCode(), Structural.Hash)" in sample and sample.count("HashCode.Combine(") == 2


# The compiler reports a use of a deprecated type, so generated code that needs one turns the report off for its own file.
def test_deprecated_declarations_carry_the_attribute_of_dotnet(tmp_path):
    source = '/// Two\n/// lines.\n@deprecated("Use Fresh")\nrecord Old {\n    /// The name.\n    name: string;\n}\nrecord Fresh { old: Old; }\nrecord Free { x: int32; }'
    files = demo(tmp_path, source)

    assert '/// <summary>\n/// Two\n/// lines.\n/// </summary>\n/// <param name="Name">The name.</param>\n[Obsolete("Use Fresh")]\npublic sealed record Old(string Name);' in files["Old.cs"]
    assert files["Fresh.cs"].startswith("#pragma warning disable CS0612, CS0618") and "#pragma warning disable CS0612, CS0618" in files["Free.cs"]


DISTANCE = """schema_version: 1
name: Distance
version: "1.0.0"
representation: float64
semantics: value
ownership: value
targets:
  cpp: {type: app::Distance, includes: [distance.hpp], adapter: {type: app::DistanceAdapter, includes: [distance.hpp], to_representation: to, from_representation: from}}
  csharp: {type: App.Maps.Distance, adapter: {type: App.Maps.DistanceAdapter, to_representation: To, from_representation: From}}
"""


# The app's own type keeps its full name, and only its adapter converts it.
def test_an_external_type_is_converted_by_the_adapter_of_the_app(tmp_path):
    folder = tmp_path / "geo"
    folder.mkdir()
    (folder / "distance.yaml").write_text(DISTANCE, encoding="utf-8")
    (folder / "geo.idl").write_text("record Trip { length: Distance; spare: optional<Distance>; stops: list<Distance>; }\ninterface Map +cpp { far(least: Distance): list<optional<Distance>>; }\n", encoding="utf-8")
    config = folder / "module.yaml"
    config.write_text("module: {name: geo}\nsources: [geo.idl]\nexternal_types: [distance.yaml]\ntargets: {cpp: {}, csharp: {}}\n", encoding="utf-8")
    files = generated(config, tmp_path / "out")
    bridge, trip = files["Internal/GeoModule.cs"], files["Trip.cs"]

    assert "public sealed record Trip(global::App.Maps.Distance Length, global::App.Maps.Distance? Spare, IReadOnlyList<global::App.Maps.Distance> Stops);" in trip
    assert "ReadDistance(this Reader reader) => Conversion.Convert(global::App.Maps.DistanceAdapter.From, reader.ReadDouble());" in bridge
    assert "WriteDistance(this Writer writer, global::App.Maps.Distance value) => writer.Write(Conversion.Convert(global::App.Maps.DistanceAdapter.To, value));" in bridge
    assert "new(reader.ReadDistance(), reader.ReadBoolean() ? (global::App.Maps.Distance?)reader.ReadDistance() : null, reader.ReadList(reader.ReadDistance));" in trip


# The module that describes an external type converts it, also when only the module that imports it uses the type.
def test_an_imported_external_type_is_converted_in_the_module_that_describes_it(tmp_path):
    config = importing(tmp_path, "import shared.Distance;\nrecord Leg { length: Distance; }\n", "Drawing")
    (tmp_path / "shared/distance.yaml").write_text(DISTANCE, encoding="utf-8")
    shared = tmp_path / "shared/module.yaml"
    shared.write_text(shared.read_text(encoding="utf-8").replace("targets:", "external_types: [distance.yaml]\ntargets:"), encoding="utf-8")
    files = generated(config, tmp_path / "out")

    assert "using Geometry.Internal;" in files["Leg.cs"] and "new(reader.ReadDistance());" in files["Leg.cs"]
    assert "ReadDistance(this Reader reader)" in generated(shared, tmp_path / "shared-out")["Internal/SharedModule.cs"]


# The ledger is the app that CI builds and runs, so its files stay the ones its checks compile with.
def test_the_ledger_example_generates_its_module_and_its_support(tmp_path):
    compiler = Compiler.from_file(EXAMPLES / "csharp/module.yaml")
    files = compiler.generate("csharp", tmp_path / "out")
    support, _ = compiler.shared_support

    assert {"csharp/Ledger.cs", "csharp/Internal/LedgerModule.cs", "bridge/wire/ledger/Ledger.cpp", "bridge/common/ledger/Ledger.cpp"} <= set(files)
    assert {"csharp/ServiceRegistry.cs", "csharp/Internal/Reader.cs", "csharp/Internal/Binary.cs", "wire/wire-functions.cpp", "cmake/wire.cmake"} <= set(support)
    assert not any(name.startswith(("dart/", "wasm/")) for name in support)
    assert 'internal const string Name = "ledger";' in support["csharp/Internal/Binary.cs"].decode("utf-8")
