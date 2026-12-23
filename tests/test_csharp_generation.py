from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLES = Path(__file__).resolve().parents[1] / "examples"


def project(path: Path, source: str, settings: str = "{}") -> Path:
    path.mkdir()
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  csharp: {settings}\n", encoding="utf-8")
    return config


def test_the_ledger_example_generates_a_csharp_assembly_and_its_native_glue(tmp_path):
    files = Compiler.from_file(EXAMPLES / "csharp/module.yaml").generate("csharp", tmp_path / "out")
    tmp_path = tmp_path / "out"
    ledger = (tmp_path / "csharp/Ledger.cs").read_text(encoding="utf-8")
    accountant = (tmp_path / "csharp/Accountant.cs").read_text(encoding="utf-8")
    binding = (tmp_path / "csharp/LedgerBinding.cs").read_text(encoding="utf-8")
    bank = (tmp_path / "csharp/Bank.cs").read_text(encoding="utf-8")
    glue = (tmp_path / "ledger-csharp.cpp").read_text(encoding="utf-8")
    constants = (tmp_path / "csharp/LedgerConstants.cs").read_text(encoding="utf-8")

    assert {"ledger-csharp.cpp", "csharp/Entry.cs", "csharp/Kind.cs", "csharp/AccountantProxy.cs", "csharp/AccountantDispatcher.cs", "csharp/ClockService.cs", "csharp/PolyGlueServices.cs"} <= set(files)
    assert "csharp/LedgerProxy.cs" not in files
    assert (tmp_path / "support/csharp/runtime/ServiceRegistry.cs").is_file() and (tmp_path / "support/csharp/csharp-bridge.cpp").is_file()
    assert not (tmp_path / "support/dart").exists()
    assert "namespace Books;" in ledger and "public class Ledger : global::System.IDisposable, global::PolyGlue.PolyGlueHeld" in ledger
    # A derived interface registers under every base when the assembly loads, even a base of the imported rates module, so a reference received or bound as that base becomes the most derived interface.
    services = (tmp_path / "csharp/PolyGlueServices.cs").read_text(encoding="utf-8")
    assert 'PolyGlueDescendants.Register("rates.RateSource", new PolyGlueDescendant(1, static owner => PolyGlueNative.SupportsLedgerSpotSource(owner.Token) == (uint)PolyGlueStatus.Ok ? new global::Books.SpotSourceProxy(owner) : null,' in services
    assert "static value => value is global::Books.SpotSource derived ? SpotSourceBinding.PolyGlueBindAs(derived) : null));" in services
    assert "public static global::Books.Ledger Create(string owner) => LedgerBinding.Create(owner);" in ledger
    assert "public interface Accountant : global::PolyGlue.PolyGlueImplementable" in accountant and "void OnEntry(global::Books.Entry entry);" in accountant
    ticker = (tmp_path / "csharp/Ticker.cs").read_text(encoding="utf-8")
    assert "public global::PolyGlue.PolyGlueStream<global::Books.Amount> Payments(int count)" in ticker
    assert 'extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_take_' in glue
    scanner = (tmp_path / "csharp/ScannerBinding.cs").read_text(encoding="utf-8")
    assert "global::PolyGlue.PolyGlueData.Encode(receipt, polyglueCall, polyglueCall.Input, 0);" in scanner and "return global::PolyGlue.PolyGlueData.Adopt(polyglueCall.Output, 0);" in scanner
    assert "polyglue::detail::DataLease::write(argument1, [&](::polyglue::abi::MutableBytesView view1) noexcept {" in glue
    auditor = (tmp_path / "csharp/AuditorDispatcher.cs").read_text(encoding="utf-8")
    assert "global::PolyGlue.PolyGlueData.Borrow(input, 0)" in auditor and "global::PolyGlue.PolyGlueData.Retain(input, 0)" in auditor and "global::PolyGlue.PolyGlueData.Encode(value, transfer, output, 0);" in auditor and "transfer.Commit();" in auditor
    assert "const polyglue::detail::DataLoan loan1(arg1);" in glue and "const auto released = polyglue_data_release(value, nullptr);" in glue
    assert "global::Books.AccountantBinding.PolyGlueEncode(accountant, polyglueCall, polyglueCall.Input, 0);" in binding and "PolyGlueException.Check(polyglueStatus, polyglueDetails);" in binding
    assert "Task<global::Books.Amount> SettleAsync(int delay, global::System.Threading.CancellationToken cancellationToken = default)" in bank
    assert "public global::System.Threading.Tasks.Task CloseAsync(" in bank
    assert 'extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_take_ledger_bank_settle(' in glue
    assert "polyglue_csharp_service_set_ledger_clock(std::intptr_t key)" in glue
    assert "public const long Lowest = long.MinValue;" in constants and 'public const string Greeting = "Ol\\u00e1";' in constants
    assert "public static readonly float Half = global::System.BitConverter.UInt32BitsToSingle(0x3F000000U);" in constants
    assert "/// <summary>\n/// A ledger implemented in C++. C# creates it with its static factory and calls it directly.\n/// </summary>" in ledger


def test_csharp_values_cover_every_scalar_optional_and_reference_direction(tmp_path):
    source = """
@deprecated("Use Measure")
record Sample {
    flag: bool;
    tiny: uint8;
    wide: uint64;
    single: float32;
    measure: float64;
    data: bytes;
    maybe: optional<int16>;
    event: uint32;
}

interface Echo +csharp {
    reflect(sample: Sample): Sample;
    give(): Echo;
}

interface Checks +cpp {
    static reset(): void;
}
"""
    Compiler.from_file(project(tmp_path / "values", source, "{namespace: App.Values}")).generate("csharp", tmp_path / "out")
    record = (tmp_path / "out/csharp/Sample.cs").read_text(encoding="utf-8")
    codecs = (tmp_path / "out/csharp/PolyGlueCodecs.cs").read_text(encoding="utf-8")
    dispatcher = (tmp_path / "out/csharp/EchoDispatcher.cs").read_text(encoding="utf-8")
    binary = (tmp_path / "out/support/csharp/runtime/PolyGlueBinary.cs").read_text(encoding="utf-8")
    native = (tmp_path / "out/csharp/PolyGlueNative.cs").read_text(encoding="utf-8")

    assert "public Sample(bool flag, byte tiny, ulong wide, float single, double measure, byte[] data, short? maybe, uint @event)" in record
    assert "global::System.ArgumentNullException.ThrowIfNull(data);" in record and "Data = (byte[])data.Clone();" in record
    assert '[global::System.Obsolete("Use Measure")]' in record
    assert "words[offset + 2] = (ulong)value.Wide;" in codecs and "PolyGlueWords.EncodeFloat32(value.Single)" in codecs
    assert "unchecked((short)words[offset + 6 + 1])" in codecs and "PolyGlueWords.DecodeBool(words[offset + 0])" in codecs
    assert "var argument1 = PolyGlueCodecs.ReadSample(input, 0, inputValues);" in dispatcher
    assert "global::App.Values.EchoBinding.PolyGlueEncode(value, transfer, output, 0);" in dispatcher
    assert 'internal const string Name = "demo_native";' in binary and not (tmp_path / "out/csharp/PolyGlueLibrary.cs").exists()
    assert (tmp_path / "out/csharp/Checks.cs").exists() and not (tmp_path / "out/csharp/ChecksService.cs").exists()
    assert "private static readonly uint Contract = PolyGlueHost.Status != (uint)PolyGlueStatus.Ok ? PolyGlueHost.Status : CheckContract(" in native


def test_csharp_glue_releases_the_references_an_implementation_returns_inside_lists(tmp_path):
    source = "interface Shelf { name(): string; } enum Why { Lost = 1 } record Rack { shelves: list<Shelf>; spare: optional<list<Shelf>>; outcome: Result<list<Shelf>, Why>; } interface Store +csharp { rack(): Rack; }"
    Compiler(project(tmp_path / "rack", source)).generate("csharp", tmp_path / "out")
    glue = (tmp_path / "out/demo-csharp.cpp").read_text(encoding="utf-8")

    assert "WordBridge::releaseDemoRack(value);" in glue
    assert "polyglue_provider_release(value.shelves.items[index0], nullptr);" in glue
    assert "if (value.present != 0) {" in glue
    assert "polyglue_provider_release(value.payload.success.items[index0], nullptr);" in glue


def test_csharp_enums_and_flags_check_every_value(tmp_path):
    source = """
enum Mode {
    Ready = 0,
    Busy = -2,
}

flags Access {
    Read = 1,
    Write = 4,
}

record Request {
    mode: Mode;
    access: Access;
}

interface Gate +cpp {
    pass(request: Request): Mode;
}
"""
    Compiler.from_file(project(tmp_path / "enums", source)).generate("csharp", tmp_path / "out")
    codecs = (tmp_path / "out/csharp/PolyGlueCodecs.cs").read_text(encoding="utf-8")
    access = (tmp_path / "out/csharp/Access.cs").read_text(encoding="utf-8")

    assert "global::Demo.Mode.Ready or global::Demo.Mode.Busy => unchecked((uint)(int)value)," in codecs
    assert "-2 => global::Demo.Mode.Busy," in codecs and "(word & ~5UL) != 0" in codecs
    assert "[global::System.Flags]\npublic enum Access : uint" in access


def test_csharp_constants_keep_exact_values(tmp_path):
    source = """
const Enabled: bool = true;
const Disabled: bool = false;
const Smallest: int8 = -128;
const Few: int16 = -5;
const Mask: uint32 = 4294967295;
const Large: uint64 = 18446744073709551615;
const Offset: int64 = -7;
const Ratio: float64 = -0.0;
"""
    Compiler.from_file(project(tmp_path / "constants", source)).generate("csharp", tmp_path / "out")
    constants = (tmp_path / "out/csharp/DemoConstants.cs").read_text(encoding="utf-8")

    assert "public const bool Enabled = true;" in constants and "public const bool Disabled = false;" in constants
    assert "public const sbyte Smallest = sbyte.MinValue;" in constants and "public const short Few = (short)(-5);" in constants
    assert "public const uint Mask = 4294967295U;" in constants and "public const ulong Large = 18446744073709551615UL;" in constants
    assert "public const long Offset = -7L;" in constants
    assert "public static readonly double Ratio = global::System.BitConverter.UInt64BitsToDouble(0x8000000000000000UL);" in constants


def test_csharp_names_take_their_csharp_annotation(tmp_path):
    source = '@csharp.name("Shelf") record Box { @csharp.name("Size") count: int32; } enum Feeling { @csharp.name("Glad") Happy = 0 } @csharp.name("Meter") interface Gauge +cpp { @csharp.name("Measure") static plot(@csharp.name("amount") count: int32, box: Box, feeling: Feeling): Box; }'
    Compiler.from_file(project(tmp_path / "names", source)).generate("csharp", tmp_path / "out")
    shelf = (tmp_path / "out/csharp/Shelf.cs").read_text(encoding="utf-8")
    meter = (tmp_path / "out/csharp/Meter.cs").read_text(encoding="utf-8")
    feeling = (tmp_path / "out/csharp/Feeling.cs").read_text(encoding="utf-8")

    assert "public Shelf(int size)" in shelf and "public int Size { get; }" in shelf and "Glad = 0," in feeling
    assert "public static global::Demo.Shelf Measure(int amount, global::Demo.Shelf box, global::Demo.Feeling feeling)" in meter


def test_csharp_binding_locals_never_shadow_parameters(tmp_path):
    source = "interface Ledger +cpp { static open(): Ledger; note(status: int32, call: string, operation: int64, owner: string, details: bool): int32; async post(status: int32, call: string, operation: int64, owner: string, details: bool): int32; }"
    Compiler.from_file(project(tmp_path / "locals", source)).generate("csharp", tmp_path / "out")
    binding = (tmp_path / "out/csharp/LedgerBinding.cs").read_text(encoding="utf-8")

    assert "Note(PolyGlueOwner polyglueOwner, int status, string call, long operation, string owner, bool details)" in binding
    assert "var polyglueStatus = PolyGlueNative.InvokeDemoLedgerNote(polyglueCall.Lease(polyglueOwner)" in binding and "PolyGlueException.Check(polyglueStatus, polyglueDetails);" in binding
    assert "PostAsync(PolyGlueOwner polyglueOwner, int status, string call, long operation, string owner, bool details, global::System.Threading.CancellationToken cancellationToken)" in binding
    assert "polyglueStatus = PolyGlueNative.StartDemoLedgerPost(polyglueTarget, polyglueCall.Input, polyglueCall.InputValues, polyglueOperation.Pending);" in binding


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("interface Tool +cpp { name(): string; } interface Brush : Tool +cpp +csharp { paint(): string; }", "C# can implement Brush only when it can also implement every interface it inherits"),
        ("record Page<T> { items: list<T>; } specialize Page<int32> as Counts; specialize Page<int32> as Totals;", "C# names a generic instance after its specialize name, so Totals and Counts"),
    ],
)
def test_csharp_rejects_what_it_cannot_generate_yet(tmp_path, source, message):
    with pytest.raises(SemanticError) as error:
        Compiler.from_file(project(tmp_path / "demo", source)).generate("csharp", tmp_path / "out")

    assert error.value.code == "NATIVE_UNSUPPORTED" and message in str(error.value)


@pytest.mark.parametrize(
    ("source", "settings", "message"),
    [
        ("record Demo { name: string; }", "{}", "matches a segment of the namespace Demo"),
        ("record ServiceRegistry { name: string; }", "{}", "C# type name ServiceRegistry collides"),
        ("record JobProxy { name: string; } interface Job +csharp { run(): void; }", "{}", "C# type name JobProxy collides"),
        ("record Item { item: string; }", "{}", "C# member Item.Item collides"),
        ("variant Shape { deconstruct: int32; Empty; }", "{}", "C# member Shape.Deconstruct collides"),
        ("record Repo { clone: string; }", "{}", "C# member Repo.Clone collides"),
        ("variant Reading { Value: string; Nothing; }", "{}", "C# member Reading.Value collides"),
        ("interface Tool +cpp { use(polyglueOwner: string): void; }", "{}", "C# name polyglueOwner of Tool.Use starts with polyglue"),
        ("interface Tool +cpp { polyGlueAdopt(): void; }", "{}", "C# name PolyGlueAdopt of Tool.PolyGlueAdopt starts with polyglue"),
        ("record PolyGlueHeld { name: string; }", "{}", "C# type name PolyGlueHeld collides"),
        ("interface Store +cpp { async load(id: int32): string; async load(id: int32, token: CancellationToken): string; }", "{}", "C# overloads of Store.LoadAsync have the same parameter types"),
        ("interface Job +cpp { dispose(): void; }", "{}", "C# method Job.Dispose collides"),
        ("interface Finder +cpp { find(name: string): int32; find(name: optional<string>): int32; find(id: int32): int32; find(id: optional<int32>): int32; }", "{}", "C# overloads of Finder.Find have the same parameter types"),
        ("interface Finder { find(names: list<string>): int32; } interface Seeker : Finder { find(names: list<optional<string>>): int32; }", "{}", "C# overloads of Seeker.Find have the same parameter types"),
    ],
)
def test_csharp_rejects_colliding_names(tmp_path, source, settings, message):
    with pytest.raises(SemanticError) as error:
        Compiler.from_file(project(tmp_path / "demo", source, settings)).generate("csharp", tmp_path / "out")

    assert error.value.code == "CSHARP_NAME_COLLISION" and message in str(error.value)


# The generated classes hold their native reference behind an internal interface, so an app can use the name for an operation or a field.
def test_csharp_leaves_the_name_owner_to_the_app(tmp_path):
    source = "record Desk { owner: string; } interface Shop +cpp { owner(): string; } interface Stand +cpp +csharp { owner(): Desk; }"
    Compiler.from_file(project(tmp_path / "demo", source)).generate("csharp", tmp_path / "out")

    generated = tmp_path / "out/csharp"
    assert "public string Owner() => global::Demo.ShopBinding.Owner(storedOwner);" in (generated / "Shop.cs").read_text(encoding="utf-8")
    assert "public global::Demo.Desk Owner() => global::Demo.StandBinding.Owner(storedOwner);" in (generated / "StandProxy.cs").read_text(encoding="utf-8")


def importing(path: Path, source: str, namespace: str) -> Path:
    shared = path / "shared"
    shared.mkdir(parents=True)
    (shared / "shared.idl").write_text("enum Side { Left = 0, Right = 1 }\nrecord Point { x: int32; side: Side; }\n", encoding="utf-8")
    (shared / "module.yaml").write_text("module: {name: shared}\nsources: [shared.idl]\ntargets:\n  cpp: {include_prefix: shared}\n  csharp: {namespace: Geometry}\n", encoding="utf-8")
    user = path / "user"
    user.mkdir()
    (user / "user.idl").write_text(source, encoding="utf-8")
    (user / "module.yaml").write_text(f"module: {{name: user}}\nsources: [user.idl]\ndependencies:\n  shared: {{path: ../shared/module.yaml}}\ntargets:\n  csharp: {{namespace: {namespace}}}\n", encoding="utf-8")
    return user / "module.yaml"


# An importing module names the declarations of its dependencies through their namespace, and reaches their codecs there.
def test_csharp_imports_reach_their_dependency_namespace(tmp_path):
    config = importing(tmp_path, "import shared.{Point, Side};\nrecord Line { start: Point; sides: list<Side>; }\n", "Drawing")
    Compiler.from_file(config).generate("csharp", tmp_path / "out")
    codecs = (tmp_path / "out" / "csharp" / "PolyGlueCodecs.cs").read_text(encoding="utf-8")
    line = (tmp_path / "out" / "csharp" / "Line.cs").read_text(encoding="utf-8")

    assert "global::Geometry.PolyGlueCodecs.WritePoint(value.Start, words, offset + 0, values);" in codecs
    assert "PolyGlueArrays.WriteWords<global::Geometry.Side>(values, offset + 2, value.Sides, global::Geometry.PolyGlueCodecs.EncodeSide);" in codecs and "public Line(global::Geometry.Point start, global::Geometry.Side[] sides)" in line


def test_csharp_rejects_the_namespace_of_a_module_it_imports(tmp_path):
    with pytest.raises(SemanticError, match="uses the C# namespace Geometry of a module it imports"):
        Compiler.from_file(importing(tmp_path, "import shared.Point;\nrecord Line { start: Point; }\n", "Geometry")).generate("csharp", tmp_path / "out")


# Full names keep a type of the importing module apart from an imported one with the same name.
def test_csharp_keeps_a_type_apart_from_an_imported_one_with_its_name(tmp_path):
    Compiler.from_file(importing(tmp_path, "import shared.Point;\nrecord Side { start: Point; }\nrecord Edge { side: Side; }\n", "Drawing")).generate("csharp", tmp_path / "out")
    codecs = (tmp_path / "out/csharp/PolyGlueCodecs.cs").read_text(encoding="utf-8")

    assert "WriteSide(global::Drawing.Side value" in codecs and "ReadPoint(words, offset + 0, values)" in codecs


def test_csharp_rejects_an_invalid_namespace(tmp_path):
    with pytest.raises(SemanticError) as namespace:
        Compiler.from_file(project(tmp_path / "bad", "record Point { x: int32; }", "{namespace: app.lower}")).generate("csharp", tmp_path / "bad-out")

    assert namespace.value.code == "CONFIG_VALUE"


# A name that repeats a parameter, a property, a nested case, a keyword or a generated local still compiles, because generated code never depends on what the short name means.
def test_csharp_names_never_change_what_generated_code_means(tmp_path):
    source = """
enum Status { Active = 0, @csharp.name("new") Fresh = 1 }
record Note { text: optional<string> = null; }
record Task2 { @csharp.name("id") key: string; status: optional<Status> = Status.Active; }
record Circle { r: float64; }
@csharp.name("event") record Happening { name: string; }
variant Shape { Circle: Circle; Nothing; }
interface Store +cpp {
    static pick(first: optional<string>, present0: string, happening: Happening): Shape;
    async load(cancellationToken: string): string;
    wrap(): string;
}
"""
    Compiler.from_file(project(tmp_path / "names", source)).generate("csharp", tmp_path / "out")
    generated = {path.name: path.read_text(encoding="utf-8") for path in (tmp_path / "out/csharp").glob("*.cs")}

    assert "public Note() : this((string?)null)" in generated["Note.cs"]
    assert "this.id = id;" in generated["Task2.cs"] and "this(id, global::Demo.Status.Active)" in generated["Task2.cs"]
    assert "@new = 1," in generated["Status.cs"] and "public sealed record @event" in generated["event.cs"]
    assert "case global::Demo.Shape.Circle item:" in generated["PolyGlueCodecs.cs"] and "public Circle(global::Demo.Circle value)" in generated["Shape.cs"]
    assert "if (first is { } polyglueItem" in generated["StoreBinding.cs"] and "CancellationToken polyglueCancellationToken = default" in generated["Store.cs"]
    assert "PolyGlueWrap(PolyGlueOwner owner)" in generated["StoreBinding.cs"] and "string Wrap(PolyGlueOwner polyglueOwner)" in generated["StoreBinding.cs"]


# An interface weakens its own references also when it extends a class that weakens its own.
def test_csharp_weakens_a_derived_interface(tmp_path):
    source = "interface Base +cpp { hold(base: WeakRef<Base>): void; } interface Derived : Base +cpp { keep(all: list<WeakRef<Derived>>): void; }"
    Compiler.from_file(project(tmp_path / "weak", source)).generate("csharp", tmp_path / "out")

    for name in ("Base", "Derived"):
        assert f"PolyGlueWeakRef<global::Demo.{name}> Weaken(global::Demo.{name} value)" in (tmp_path / f"out/csharp/{name}.cs").read_text(encoding="utf-8")


# Only a member whose own equality breaks the PolyGlue rule gets a comparer, and a record that holds a capability keeps the equality of its compiler.
def test_csharp_records_compare_by_content(tmp_path):
    source = """
enum Fault { Lost = 0 }
record Plain { name: string; size: optional<int32>; outcome: Result<int32, Fault>; }
record Sample { name: string; ratio: optional<float32>; data: bytes; tags: set<string>; rooms: map<string, list<float64>>; outcome: Result<void, bytes>; }
variant Reading { Level: float64; Name: string; Off; }
interface Probe +cpp { read(): Sample; }
record Held { data: bytes; probe: Probe; }
"""
    Compiler.from_file(project(tmp_path / "equal", source)).generate("csharp", tmp_path / "out")
    plain, sample, reading, held = ((tmp_path / f"out/csharp/{name}.cs").read_text(encoding="utf-8") for name in ("Plain", "Sample", "Reading", "Held"))

    assert "Equals(" not in plain and "Equals(" not in held
    assert "public bool Equals(Sample? other)" in sample and "public override int GetHashCode()" in sample
    assert "new global::PolyGlue.PolyGlueOptionalComparer<float>(global::PolyGlue.PolyGlueFloatComparer<float>.Instance)" in sample
    assert "new global::PolyGlue.PolyGlueSetComparer<string>()" in sample and "new global::PolyGlue.PolyGlueMapComparer<string, double[]>(new global::PolyGlue.PolyGlueListComparer<double>(" in sample
    assert "new global::PolyGlue.PolyGlueResultComparer<global::PolyGlue.PolyGlueUnit, byte[]>(" in sample
    assert "public bool Equals(Level? other)" in reading and "Equals(Name? other)" not in reading
