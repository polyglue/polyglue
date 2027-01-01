from pathlib import Path

from swift_output import swift_text

from polyglue.compiler import Compiler

# The folder of the native bridge of each language in a bundle.


def module(root: Path, source: str, targets: str = "cpp: {namespace: app::hub}") -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "main.idl").write_text(source, encoding="utf-8")
    (root / "module.yaml").write_text(f"module: {{name: hub}}\nsources: [main.idl]\ntargets: {{{targets}}}\n", encoding="utf-8")
    return root / "module.yaml"


def test_weak_references_in_c_and_cpp(tmp_path):
    source = "enum Fault { Missing = 1 } interface Listener { hear(text: string): int32; } record Watch { target: WeakRef<Listener>; backup: optional<WeakRef<Listener>>; } interface Hub { keep(listener: WeakRef<Listener>): void; crowd(listeners: list<WeakRef<Listener>>): map<string, WeakRef<Listener>>; async find(watch: Watch): Result<WeakRef<Listener>, Fault>; }"
    Compiler.from_file(module(tmp_path / "hub", source)).generate("c", tmp_path / "out")
    watch = (tmp_path / "out/c/hub/watch.h").read_text(encoding="utf-8")
    header = (tmp_path / "out/c/hub/hub.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "out/cpp/hub/Hub.hpp").read_text(encoding="utf-8")

    assert "polyglue_token target; /* weak hub_listener_ref */" in watch and "const polyglue_token *backup; /* weak hub_listener_ref */" in watch
    # A weak reference is a token its receiver owns, so a call that returns one has no owner beside it.
    assert "/* listener: weak hub_listener_ref */\npolyglue_status hub_keep(hub_ref self, polyglue_token listener, polyglue_error_details **details);" in header
    assert "/* result: result of weak hub_listener_ref, or the error hub_fault */" in header

    assert "virtual void keep(polyglue::WeakRef<Listener> listener) = 0;" in cpp and "\nclass Listener;\n" in cpp and "#include <polyglue/weak-ref.hpp>" in cpp
    assert "virtual std::map<std::string, polyglue::WeakRef<Listener>> crowd(std::vector<polyglue::WeakRef<Listener>> listeners) = 0;" in cpp
    assert "polyglue::Future<polyglue::Result<polyglue::WeakRef<Listener>, Fault>> find(Watch watch);" in cpp


# Swift lends its own weak ticket for a call, retains one native code lends it and adopts one a call returns, so no ticket is released twice or kept alive.
def test_swift_weak_references_borrow_retain_and_adopt_weak_tickets(tmp_path):
    source = "interface Listener +cpp { hear(text: string): int32; } record Watch { target: WeakRef<Listener>; } interface Hub +cpp +swift { keep(listener: WeakRef<Listener>): void; current(): WeakRef<Listener>; watch(watch: Watch): Watch; }"
    Compiler.from_file(module(tmp_path / "hub", source, "swift: {}")).generate("swift", tmp_path / "out")
    swift = swift_text(tmp_path / "out")

    assert "func keep(listener: PolyGlueWeakRef<Listener>) throws" in swift and "public var target: PolyGlueWeakRef<Listener>" in swift
    assert "try object.keep(listener: Bridge.WeakRef<ListenerBridge>.read(listener))" in swift
    assert "Bridge.call(Bridge.WeakRef<ListenerBridge>.self)" in swift


# A Swift result lends the weak ticket of its success directly, since a ticket is a token and has no view to open.
def test_swift_results_lend_weak_tickets_directly(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } interface Hub +cpp +swift { find(listeners: list<WeakRef<Listener>>): Result<WeakRef<Listener>, string>; }"
    Compiler.from_file(module(tmp_path / "hub", source, "swift: {}")).generate("swift", tmp_path / "out")
    swift = swift_text(tmp_path / "out")

    assert "func find(listeners: [PolyGlueWeakRef<Listener>]) throws -> PolyGlueResult<PolyGlueWeakRef<Listener>, String>" in swift
    assert "Bridge.ValueResult<Bridge.WeakRef<ListenerBridge>, Bridge.Text>.self" in swift


# C# reads and writes a weak reference like any other value, and the support makes one from an object that came from native code.
def test_csharp_weak_references_cross_as_values(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } record Watch { target: WeakRef<Listener>; backup: optional<WeakRef<Listener>>; } interface Hub +cpp +csharp { keep(listener: WeakRef<Listener>): WeakRef<Listener>; }"
    Compiler.from_file(module(tmp_path / "hub", source, "cpp: {namespace: app::hub}, csharp: {namespace: App.Hubs}")).generate("csharp", tmp_path / "out")
    folder = tmp_path / "out/csharp"

    assert "PolyGlueWeakRef<Listener> Keep(PolyGlueWeakRef<Listener> listener);" in (folder / "Hub.cs").read_text(encoding="utf-8")
    assert "writer => writer.Write(listener), reader => reader.ReadWeakRef<Listener>()" in (folder / "Hub.cs").read_text(encoding="utf-8")
    assert "new(reader.ReadWeakRef<Listener>(), reader.ReadOptional(reader.ReadWeakRef<Listener>));" in (folder / "Watch.cs").read_text(encoding="utf-8")


# The support makes and locks the weak references of Dart, so the generated code only names their types.
def test_dart_weak_references_cross_as_values(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } record Watch { target: WeakRef<Listener>; backup: optional<WeakRef<Listener>>; } interface Hub +cpp { keep(listener: WeakRef<Listener>): WeakRef<Listener>; }"
    Compiler.from_file(module(tmp_path / "hub", source, "cpp: {namespace: app::hub}, dart: {}")).generate("dart", tmp_path / "out")
    folder = tmp_path / "out/dart/lib/src"

    assert "PolyGlueWeakRef<Listener> keep(PolyGlueWeakRef<Listener> listener);" in (folder / "hub.dart").read_text(encoding="utf-8")
    assert "const [WeakRefCodec(ListenerCodec()), OptionalCodec(WeakRefCodec(ListenerCodec()))]" in (folder / "watch.dart").read_text(encoding="utf-8")


# Python types a weak reference by its interface and hands it to the support like any other value.
def test_python_weak_references_cross_as_values(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } record Watch { target: WeakRef<Listener>; backup: optional<WeakRef<Listener>>; } interface Hub +cpp { keep(listener: WeakRef<Listener>): WeakRef<Listener>; }"
    Compiler.from_file(module(tmp_path / "hub", source, "cpp: {namespace: app::hub}, python: {}")).generate("python", tmp_path / "out")
    folder = tmp_path / "out/python/hub"

    assert "def keep(self, listener: PolyGlueWeakRef[Listener]) -> PolyGlueWeakRef[Listener]:" in (folder / "hub.py").read_text(encoding="utf-8")
    assert "    backup: PolyGlueWeakRef[Listener] | None" in (folder / "watch.py").read_text(encoding="utf-8")
