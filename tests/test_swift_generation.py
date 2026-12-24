import json
from hashlib import sha256

import pytest
from generated_files import body
from native_headers import header_declarations

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def test_swift_consumers_share_the_c_contract_and_emit_native_types(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: widgets}\nsources: [widget.idl]\n", encoding="utf-8")
    (tmp_path / "widget.idl").write_text("record Part { id: uint64; } record Widget { part: Part; let: int16; } interface Store { load(input: Widget, count: int32): Widget; reset(): void; }", encoding="utf-8")
    compiler = Compiler.from_file(config)
    swift = tmp_path / "swift"
    native = tmp_path / "native"

    assert compiler.generate("swift", swift) == ("native-abi/WidgetsNativeABI.h", "polyglue-abi.json", "widgets.swift", "native-abi/module.modulemap", "Package.swift")
    compiler.generate("c", native)

    assert header_declarations(swift / "native-abi/WidgetsNativeABI.h") == header_declarations(native / "widgets.h")
    source = (swift / "widgets.swift").read_text(encoding="utf-8")
    assert "public protocol Store: Swift.AnyObject" in source
    assert "func load(input: Widget, count: Swift.Int32) throws -> Widget" in source
    assert "public let `let`: Swift.Int16" in source
    assert "public init(part: Part, `let`: Swift.Int16)" in source
    assert "public let id: Swift.UInt64" in source
    assert "provider: any Store & Swift.Sendable" in source
    assert "struct Part" in source and source.index("struct Part") < source.index("struct Widget")
    assert body((swift / "native-abi/module.modulemap").read_text(encoding="utf-8")) == 'module WidgetsNativeABI {\n    header "WidgetsNativeABI.h"\n    export *\n}\n'
    assert "import polyglue\nimport PolyGlue\nimport WidgetsNativeABI\n" in source
    assert "public typealias ServiceRegistry = PolyGlue.ServiceRegistry" in source

    manifest = json.loads((swift / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert "support/swift/PolyGlueProviderStorage.swift" in manifest["files"]
    assert not (native / "support/swift").exists()


# A record that holds an interface has no derived equality, so only a value record reserves hashValue.
def test_a_swift_value_record_reserves_hash_value(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: widgets}\nsources: [widget.idl]\n", encoding="utf-8")
    (tmp_path / "widget.idl").write_text("interface Dial { turn(): void; } record Handle { dial: Dial; hashValue: int32; } record Probe { hashValue: int32; }", encoding="utf-8")
    output = tmp_path / "swift"

    with pytest.raises(SemanticError, match="reserve the member name hashValue: Probe") as raised:
        Compiler.from_file(config).generate("swift", output)

    assert raised.value.code == "SWIFT_NAME_COLLISION"
    assert not output.exists()


# A generated method reads its provider through self, so a parameter may be named provider but not self. A static operation and a callback have no receiver.
def test_a_swift_parameter_may_hide_the_provider_but_not_the_receiver(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: widgets}\nsources: [widget.idl]\n", encoding="utf-8")
    idl = tmp_path / "widget.idl"
    idl.write_text("callback Watch(self: int32): void; interface Dial +cpp { static find(self: int32): int32; turn(provider: int32): int32; async spin(provider: int32): int32; }", encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "swift")
    source = (tmp_path / "swift/widgets.swift").read_text(encoding="utf-8")

    assert source.count("        let owner = self.polyglueProvider.borrow()\n") == 2
    assert "let owner = provider.borrow()" not in source

    idl.write_text("interface Dial +cpp { turn(self: int32): int32; }", encoding="utf-8")

    with pytest.raises(SemanticError, match="The parameter self of Dial.turn collides with the receiver of a Swift method") as raised:
        Compiler.from_file(config).generate("swift", tmp_path / "rejected")

    assert raised.value.code == "SWIFT_NAME_COLLISION"
    assert not (tmp_path / "rejected").exists()


def test_rejects_a_swift_type_that_collides_with_the_public_support_api(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: widgets}\nsources: [widget.idl]\n", encoding="utf-8")
    (tmp_path / "widget.idl").write_text("record ServiceRegistry { id: uint64; }", encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "swift"

    with pytest.raises(SemanticError, match="Swift type conflicts") as raised:
        compiler.generate("swift", output)

    assert raised.value.code == "SWIFT_NAME_COLLISION"
    assert not output.exists()


def test_swift_lowers_nominal_values_in_nested_records(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: modes}\nsources: [modes.idl]\n", encoding="utf-8")
    idl = "enum Mode { Default = -2147483648, Current = 7 } flags Access { None = 0, Read = 1, Remote = 2147483648 } record Request { mode: Mode; access: Access; } record Envelope { input: Request; } interface Service { configure(input: Envelope): Envelope; }"
    (tmp_path / "modes.idl").write_text(idl, encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "swift"
    compiler.generate("swift", output)
    compiler.generate("cpp", tmp_path / "cpp")

    assert header_declarations(output / "native-abi/ModesNativeABI.h") == header_declarations(tmp_path / "cpp" / "modes.h")
    source = (output / "modes.swift").read_text(encoding="utf-8")
    assert "public enum Mode: Swift.Int32, Swift.Sendable" in source
    assert "case `default` = -2147483648" in source and "case current = 7" in source
    assert "public struct Access: Swift.OptionSet, Swift.Hashable, Swift.Sendable, PolyGlue.PolyGlueStructural" in source
    assert "public static let none: Self = []" in source
    assert "public static let remote: Self = Self(rawValue: 2147483648)" in source
    assert "package func polyglueFromNative(_ value: modes_envelope) throws -> Envelope" in source
    assert "func configure(input: Envelope) throws -> Envelope" in source


def test_swift_values_use_scoped_inputs_and_own_the_public_result(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: texts}\nsources: [texts.idl]\n", encoding="utf-8")
    source = "record Model { text: string; } interface Store { combine(text: string, payload: bytes, model: Model): Model; }"
    (tmp_path / "texts.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    swift = tmp_path / "swift"
    native = tmp_path / "c"
    compiler.generate("swift", swift)
    compiler.generate("c", native)

    assert header_declarations(swift / "native-abi/TextsNativeABI.h") == header_declarations(native / "texts.h")
    assert (swift / "support/swift/PolyGlueValue.swift").is_file()
    rendered = (swift / "texts.swift").read_text(encoding="utf-8")
    assert "func combine(text: Swift.String, payload: Foundation.Data, model: Model) throws -> Model" in rendered
    assert "PolyGlueSupport.Values.withView(polyglueArg1) { polyglueView1 in\n            PolyGlueSupport.Values.withView(polyglueArg2) { polyglueView2 in\n                polyglueWithNative(polyglueArg3) { polyglueView3 in" in rendered
    assert "defer { texts_model_owned_clear(&result) }" in rendered


def test_swift_async_provider_uses_sendable_inputs_and_the_shared_native_abi(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [main.idl]\n", encoding="utf-8")
    source = "record Track { name: string; data: bytes; } interface Player { async play(url: string): void; async echo(input: Track): Track; count(): int32; }"
    (tmp_path / "main.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    swift = tmp_path / "swift"
    native = tmp_path / "c"
    compiler.generate("swift", swift)
    compiler.generate("c", native)

    assert header_declarations(swift / "native-abi/DemoNativeABI.h") == header_declarations(native / "demo.h")
    output = (swift / "demo.swift").read_text(encoding="utf-8")
    assert "public struct Track: Swift.Sendable" in output
    assert "func play(url: Swift.String) async throws" in output
    assert "func echo(input: Track) async throws -> Track" in output
    assert "func count() throws -> Swift.Int32" in output
    assert "let input1: Swift.String = try PolyGlueSupport.Values.text(arg1)" in output
    assert "try await provider.play(url: input1)" in output
    assert "demo_player_echo_complete(completion, native)" in output
    assert 'PolyGlueSupport.AsyncExecution.start(completion, execution, operation: "demo.Player.play"' in output
    assert "public protocol Player: Swift.AnyObject, Swift.Sendable" in output
    assert "public func connect" not in output and "public func bind" not in output
    assert "demo_player_echo_observing(context, owner, cancellation.token, polyglueView1, &operation)" in output
    assert "polyglue_private_demo_player_echo_deliver(operation, { cookie, _, value in" in output
    assert (swift / "support/swift/PolyGlueAsyncNotification.swift").is_file()
    assert (swift / "support/swift/PolyGlueAsyncCancellation.swift").is_file()


def test_swift_results_share_the_c_abi_and_preserve_business_tags(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: auth}\nsources: [main.idl]\n", encoding="utf-8")
    source = "enum Fault { Denied = 1 } record Session { id: string; } interface Login { async signIn(): Result<Session, Fault>; clear(): Result<void, Fault>; logout(): Result<void, string>; validate(): Result<int32, int32>; }"
    (tmp_path / "main.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    swift = tmp_path / "swift"
    native = tmp_path / "native"
    compiler.generate("swift", swift)
    compiler.generate("c", native)

    assert header_declarations(swift / "native-abi/AuthNativeABI.h") == header_declarations(native / "auth.h")
    output = (swift / "auth.swift").read_text(encoding="utf-8")
    assert "public enum Fault: Swift.Int32, Swift.Sendable, PolyGlue.PolyGlueStructural, Swift.Error" in output
    assert "func signIn() async throws -> Swift.Result<Session, Fault>" in output
    assert "func clear() throws -> Swift.Result<Swift.Void, Fault>" in output
    assert "func logout() throws -> PolyGlueVoidResult<Swift.String>" in output
    assert "func validate() throws -> PolyGlueResult<Swift.Int32, Swift.Int32>" in output
    assert "return .success(())" in output
    assert "return .failure(try PolyGlueSupport.Values.text(value.payload.failure))" in output


# Every name here is also a generic parameter, a local, a member or a keyword of the generated Swift, so the generated code reaches its own name another way.
def test_swift_names_that_match_generated_names_keep_their_own_meaning(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: widgets}\nsources: [widget.idl]\n", encoding="utf-8")
    source = "record Output { value: string; } record Setting { self: int32; inout: string; hasher: int32; } interface Target { provider(): int32; } variant Choice { Self: int32; Label: string; Nothing; } interface Store { load(input: Output, setting: Setting): Choice; }"
    (tmp_path / "widget.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "swift")
    output = (tmp_path / "swift/widgets.swift").read_text(encoding="utf-8")

    assert "package func polyglueWithNative<PolyGlueOutput>(_ value: Output, _ body: (widgets_output) throws -> PolyGlueOutput) rethrows -> PolyGlueOutput {" in output
    assert "    public init(`self` selfValue: Swift.Int32, `inout`: Swift.String, hasher: Swift.Int32) {\n        self.`self` = selfValue\n        self.`inout` = `inout`\n" in output
    assert "        self.hasher.polyglueHash(into: &hasher)\n" in output
    assert "    Setting(self: value.`self`, `inout`: " in output
    assert "extension PolyGlueWeakRef where PolyGlueTarget == any Target & Swift.Sendable {" in output
    assert "    package let polyglueProvider: PolyGlueSupport.Provider\n" in output and "package func provider() throws -> Swift.Int32" in output
    assert "        native.payload.`self` = payload\n" in output and "return .`self`(value.payload.`self`)" in output


# Two enums share one C type, so an async call names the type each value converts to. The closure that reads an interface names its public type, not the proxy the conversion creates.
def test_swift_async_calls_name_the_type_of_every_value(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: widgets}\nsources: [widget.idl]\n", encoding="utf-8")
    source = 'enum Size { Small = 1, } enum Tone { Low = 1, } callback Pick(x: int32): Size; interface Node { name(): string; } interface Store { async load(size: Size, tone: Tone, @ownership("retained") pick: Pick): Tone; async owner(node: Node): Node; }'
    (tmp_path / "widget.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "swift")
    output = (tmp_path / "swift/widgets.swift").read_text(encoding="utf-8")

    assert "let input1: Size = try polyglueFromNative(arg1)" in output and "let input2: Tone = try polyglueFromNative(arg2)" in output
    assert "let input3: @Sendable (Swift.Int32) throws -> Size = try polyglue_swift_retained_widgets_pick(arg3)" in output
    assert "materialize(cookie) { () throws -> Tone in try polyglueFromNative(value) }" in output
    assert "materialize(cookie) { () throws -> any Node & Swift.Sendable in try polyglue_swift_widgets_node_Proxy(" in output


# A WeakRef lends its ticket, as a DataRef lends its bytes, wherever a value crosses alone.
def test_swift_lends_the_ticket_of_a_weak_reference(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: widgets}\nsources: [widget.idl]\n", encoding="utf-8")
    source = "interface Room +cpp { id(): int32; } variant Place { Known: WeakRef<Room>; Unknown; } callback Find(x: int32): WeakRef<Room>; interface Store { async last(): WeakRef<Room>; find(finder: Find): Place; }"
    (tmp_path / "widget.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "swift")
    output = (tmp_path / "swift/widgets.swift").read_text(encoding="utf-8")

    assert "_ = widgets_store_last_complete(completion, value.borrow())" in output
    assert "return submit(resultCookie, value.borrow())" in output
    assert "        native.payload.known = payload.borrow()\n" in output


# The generated package compiles the support folders whole, so a support file that a newer generator dropped would still be compiled.
def test_a_retired_swift_support_file_stops_the_generation(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text("record Point { x: int32; }", encoding="utf-8")
    compiler = Compiler.from_file(config)
    root = tmp_path / "output"
    compiler.generate("swift", root)
    dropped = root / "support/swift/PolyGlueDropped.swift"
    dropped.write_text("struct Dropped {}\n", encoding="utf-8")
    manifest = json.loads((root / "polyglue-manifest.json").read_text(encoding="utf-8"))
    manifest["files"]["support/swift/PolyGlueDropped.swift"] = sha256(dropped.read_bytes()).hexdigest()
    manifest["input_fingerprint"] = "0" * 64
    (root / "polyglue-manifest.json").write_text(json.dumps(manifest), encoding="utf-8")

    with pytest.raises(SemanticError, match=r"PolyGlueDropped\.swift.*--cleanup-retired") as raised:
        compiler.generate("swift", root)

    assert raised.value.code == "OUTPUT_RETIRED"
    compiler.generate("swift", root, cleanup_retired=True)
    assert not dropped.exists()
