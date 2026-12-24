from pathlib import Path

import pytest
from native_headers import read_header

from polyglue.compiler import Compiler


def module(root: Path, source: str, targets: str = "cpp: {namespace: app::hub}") -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "main.idl").write_text(source, encoding="utf-8")
    (root / "module.yaml").write_text(f"module: {{name: hub}}\nsources: [main.idl]\ntargets: {{{targets}}}\n", encoding="utf-8")
    return root / "module.yaml"


def test_weak_references_cross_as_weak_tickets_that_c_copies_and_cpp_locks(tmp_path):
    source = "interface Listener { hear(text: string): int32; } record Watch { target: WeakRef<Listener>; backup: optional<WeakRef<Listener>>; } interface Hub { keep(listener: WeakRef<Listener>): void; current(): WeakRef<Listener>; watch(watch: Watch): Watch; }"
    Compiler.from_file(module(tmp_path / "hub", source)).generate("cpp", tmp_path / "out")
    header = read_header(tmp_path / "out/hub.h")
    cpp = read_header(tmp_path / "out/hub.hpp")

    assert "polyglue_token target;" in header and "polyglue_weak_retain(" in header and "polyglue_weak_clear(" in header
    assert "virtual void keep(::polyglue::WeakRef<Listener> listener) = 0;" in cpp
    assert "::polyglue::detail::WeakRefAbi::retain<::app::hub::Listener>(" in cpp and "::polyglue::detail::WeakRefAbi::token(" in cpp
    assert "struct WeakTraits<::app::hub::Listener> {" in cpp


# Swift lends its own weak ticket for a call, retains one native code lends it and adopts one a call returns, so no ticket is released twice or kept alive.
def test_swift_weak_references_borrow_retain_and_adopt_weak_tickets(tmp_path):
    source = "interface Listener +cpp { hear(text: string): int32; } record Watch { target: WeakRef<Listener>; } interface Hub +cpp +swift { keep(listener: WeakRef<Listener>): void; current(): WeakRef<Listener>; watch(watch: Watch): Watch; }"
    Compiler.from_file(module(tmp_path / "hub", source, "swift: {}")).generate("swift", tmp_path / "out")
    swift = (tmp_path / "out/hub.swift").read_text(encoding="utf-8")

    assert "func keep(listener: PolyGlueWeakRef<Listener>) throws" in swift
    assert "hub_hub_keep(owner, polyglueArg1.borrow(), &polyglueDetails)" in swift
    assert "return try polyglueWeak_hub_listener(taking: result)" in swift
    assert "try provider.keep(listener: try polyglueWeak_hub_listener(retaining: arg1))" in swift
    assert "extension PolyGlueWeakRef where PolyGlueTarget == Listener {" in swift


# A Swift result lends the weak ticket of its success directly, since a ticket is a token and has no view to open.
def test_swift_results_lend_weak_tickets_directly(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } interface Hub +cpp +swift { find(listeners: list<WeakRef<Listener>>): Result<WeakRef<Listener>, string>; }"
    Compiler.from_file(module(tmp_path / "hub", source, "swift: {}")).generate("swift", tmp_path / "out")
    swift = (tmp_path / "out/hub.swift").read_text(encoding="utf-8")

    assert "try body(hub_result_13_weak_listener_string_success(payload.borrow()))" in swift
    assert "func find(listeners: Swift.Array<PolyGlueWeakRef<Listener>>) throws -> PolyGlueResult<PolyGlueWeakRef<Listener>, Swift.String>" in swift


# An Objective-C result names its weak success after the interface, so results of weak references to two interfaces never share a class, and a list accepts only weak references.
def test_objc_weak_results_name_their_interface(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } interface Speaker +cpp { say(): int32; } interface Hub +cpp +objc { find(listeners: list<WeakRef<Listener>>): Result<WeakRef<Listener>, string>; pick(): Result<WeakRef<Speaker>, string>; }"
    Compiler.from_file(module(tmp_path / "hub", source, "objc: {}")).generate("objc", tmp_path / "out")
    header = (tmp_path / "out/objc/hub-hub.h").read_text(encoding="utf-8")
    conversions = (tmp_path / "out/objc/records-private.h").read_text(encoding="utf-8")

    assert "- (nullable HubListenerWeakStringResult *)find:(NSArray<PolyGlueObjcWeakRef<HubListener *> *> *)listeners" in header
    assert "- (nullable HubSpeakerWeakStringResult *)pick" in header
    assert "capture.requireObject(value, [PolyGlueObjcWeakRef class]);" in conversions
    assert "#import <polyglue/objc-weak-ref.h>" in (tmp_path / "out/objc/hub-result-13-weak-listener-string.h").read_text(encoding="utf-8")


# Objective-C lends its own weak ticket for a call, retains one native code lends it and adopts one a call returns, and locks it through the adopt of its interface.
def test_objc_weak_references_borrow_retain_and_adopt_weak_tickets(tmp_path):
    source = "interface Listener +cpp { hear(text: string): int32; } record Watch { target: WeakRef<Listener>; } interface Hub +cpp +objc { keep(listener: WeakRef<Listener>): void; current(): WeakRef<Listener>; watch(watch: Watch): Watch; }"
    Compiler.from_file(module(tmp_path / "hub", source, "objc: {}")).generate("objc", tmp_path / "out")
    header = (tmp_path / "out/objc/hub-hub.h").read_text(encoding="utf-8")
    implementation = (tmp_path / "out/objc/hub-hub.mm").read_text(encoding="utf-8")

    assert "#import <polyglue/objc-weak-ref.h>" in header
    assert "- (BOOL)keep:(PolyGlueObjcWeakRef<HubListener *> *)listener" in header
    assert "polyglue::ObjcWeak::adopt(result, polyglue::ObjcWeak::opener<hub_listener_table>())" in implementation
    assert "polyglue::ObjcWeak::retain(arg1, polyglue::ObjcWeak::opener<hub_listener_table>())" in implementation


# Kotlin lends its own weak ticket for a call, retains one native code lends an implementation, adopts one a call returns and transfers a new one from an implementation, and locks it through the adopt of its interface.
def test_kotlin_weak_references_borrow_retain_adopt_and_transfer_weak_tickets(tmp_path):
    source = "interface Listener +cpp { hear(text: string): int32; } interface Hub +cpp +kotlin { keep(listener: WeakRef<Listener>): void; current(): WeakRef<Listener>; }"
    Compiler.from_file(module(tmp_path / "hub", source, "kotlin: {package: app.hub}")).generate("kotlin", tmp_path / "out")
    binding = (tmp_path / "out/kotlin/app/hub/HubBinding.kt").read_text(encoding="utf-8")
    weak = (tmp_path / "out/kotlin/app/hub/ListenerWeakRef.kt").read_text(encoding="utf-8")
    glue = (tmp_path / "out/hub-kotlin.cpp").read_text(encoding="utf-8")

    assert "polyglueExchange.held().add(`listener`)" in binding and "`listener`.borrow().copyInto(polyglueInput, 0)" in binding
    assert "polyglue.support.PolyGlueWeakRef.adopt(polyglueResult, 0, { polyglueOwner -> ListenerBinding.adopt(polyglueOwner, 0) })" in binding
    assert "polyglue.support.PolyGlueWeakRef.retained(" in binding and ".transfer().copyInto(" in binding
    assert "public fun Listener.toWeakRef(): polyglue.support.PolyGlueWeakRef<Listener>" in weak
    assert "polyglue_weak_release(nativeResult, nullptr);" in glue and "polyglue_weak_release(value, nullptr)" in glue


# Java reuses the Kotlin exchange rules with Java lambdas, and each weak target gets a static weaken().
def test_java_weak_references_open_through_the_binding_and_weaken_statically(tmp_path):
    source = "interface Listener +cpp { hear(text: string): int32; } interface Hub +cpp +java { keep(listener: WeakRef<Listener>): void; current(): WeakRef<Listener>; }"
    Compiler.from_file(module(tmp_path / "hub", source, "java: {package: app.hub}")).generate("java", tmp_path / "out")
    binding = (tmp_path / "out/java/app/hub/HubBinding.java").read_text(encoding="utf-8")
    listener = (tmp_path / "out/java/app/hub/Listener.java").read_text(encoding="utf-8")

    assert "polyglue.support.PolyGlueWeakRef.adopt(polyglueResult, 0, polyglueOwner -> ListenerBinding.read(polyglueOwner, 0, polyglue.support.PolyGlueExchange.caller()))" in binding
    assert "polyglue.support.Values.writeReference(polyglue.support.Values.require(listener).borrow(), polyglueInput, 0);" in binding
    assert "public static polyglue.support.PolyGlueWeakRef<Listener> weaken(Listener value) {" in listener


# Python lends its own weak ticket for a call, adopts one a call returns, retains one an implementation receives and transfers a new one from an implementation, and each weak target gets weaken().
def test_python_weak_references_lend_adopt_retain_and_transfer_weak_tickets(tmp_path):
    source = "interface Listener +cpp { hear(text: string): int32; } interface Hub +cpp +python { keep(listener: WeakRef<Listener>): void; current(): WeakRef<Listener>; }"
    Compiler.from_file(module(tmp_path / "hub", source, "python: {}")).generate("python", tmp_path / "out")
    bindings = (tmp_path / "out/python/hub/bindings.py").read_text(encoding="utf-8")

    assert "from polyglue_support import weak_ref as polyglue_weak_ref" in bindings
    assert "polyglue_weak_ref.PolyGlueWeakRef.lend(listener)" in bindings and "polyglue_weak_ref.PolyGlueWeakRef.transfer(" in bindings
    assert "polyglue_weak_ref.PolyGlueWeakRef(polyglue_token(words, 0), True, lambda owner: polyglue_receive_hub_listener(owner, True))" in bindings
    assert "polyglue_weak_ref.PolyGlueWeakRef.retained(polyglue_token(words, 0), lambda owner: polyglue_receive_hub_listener(owner, True))" in bindings
    assert 'def weaken(value: "Listener") -> "polyglue_weak_ref.PolyGlueWeakRef[Listener]":' in bindings


# Inside a value, a managed caller lends its weak ticket and adopts the one a call returns, an implementation retains the one it receives and transfers a new one, and the word glue retains, releases and forgets weak tickets, skipping an empty one.
def test_word_targets_pass_weak_references_inside_records_and_optionals(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } record Watch { target: WeakRef<Listener>; backup: optional<WeakRef<Listener>>; } interface Hub +cpp +kotlin +java +python { watch(watch: Watch): Watch; }"
    targets = "cpp: {namespace: app::hub}, kotlin: {package: app.hub.kotlin, model_source: kotlin}, java: {package: app.hub}, python: {}"
    compiler = Compiler.from_file(module(tmp_path / "hub", source, targets))

    for target in ("kotlin", "java", "python"):
        compiler.generate(target, tmp_path / target)

    kotlin = (tmp_path / "kotlin/kotlin/app/hub/kotlin/Watch.kt").read_text(encoding="utf-8")
    java = (tmp_path / "java/java/app/hub/PolyGlueCodecs.java").read_text(encoding="utf-8")
    python = (tmp_path / "python/python/hub/bindings.py").read_text(encoding="utf-8")
    glue = (tmp_path / "python/hub-python.cpp").read_text(encoding="utf-8")

    assert "polyglue.support.PolyGlueWeakRef.fromWords(" in kotlin and "polyglue.support.PolyGlueWeakRef.toWords(" in kotlin
    assert "System.arraycopy(polyglue.support.PolyGlueWeakRef.toWords(" in java
    assert "polyglue_weak_ref.PolyGlueWeakRef.transfer(value.target, exchange) if transfer else polyglue_weak_ref.PolyGlueWeakRef.lend(value.target)" in python
    assert " if adoption.owned else polyglue_weak_ref.PolyGlueWeakRef.retained(" in python
    assert "polyglue_provider_is_empty(value.target) ? ::polyglue::Status::Ok : static_cast<::polyglue::Status>(polyglue_weak_retain(value.target, &retained, nullptr))" in glue
    assert "polyglue::detail::WordReferences::forget(" in glue and "if (!polyglue_provider_is_empty(value.target)) {\n            polyglue_weak_release(value.target, nullptr);" in glue


# C# lends a weak ticket through its call and adopts a returned one, an implementation retains a lent one and transfers its result, a record codec decides at run time, and each weak target gets Weaken.
def test_csharp_weak_references_lend_adopt_retain_and_transfer_weak_tickets(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } record Watch { target: WeakRef<Listener>; backup: optional<WeakRef<Listener>>; } interface Hub +cpp +csharp { keep(listener: WeakRef<Listener>): WeakRef<Listener>; watch(watch: Watch): Watch; }"
    Compiler.from_file(module(tmp_path / "hub", source, "cpp: {namespace: app::hub}, csharp: {namespace: App.Hubs}")).generate("csharp", tmp_path / "out")
    sources = {path.name: path.read_text(encoding="utf-8") for path in (tmp_path / "out/csharp").glob("*.cs")}
    weak = "global::PolyGlue.PolyGlueWeakRef<global::App.Hubs.Listener>"
    opener = "static (owner, at) => global::App.Hubs.ListenerBinding.PolyGlueAdopt(owner, at)"

    assert f"{weak}.Encode(listener, polyglueCall, polyglueCall.Input, 0);" in sources["HubBinding.cs"] and f"{weak}.Adopt(polyglueCall.Output, 0, {opener})" in sources["HubBinding.cs"]
    assert f"{weak}.Retain(" in sources["HubDispatcher.cs"] and f"{weak}.Encode(value, transfer, output, 0);" in sources["HubDispatcher.cs"]
    assert f"{weak}.Retain(words, offset + 0, {opener})" in sources["PolyGlueCodecs.cs"] and f"{weak}.Encode(value.Target, references, words, offset + 0);" in sources["PolyGlueCodecs.cs"]
    assert f"public static unsafe {weak} Weaken(global::App.Hubs.Listener value)" in sources["Listener.cs"]


# JavaScript decides the ownership of a weak ticket through the exchange of its call, imports the weak helpers only when a type names a WeakRef, and declares weaken on each weak target.
def test_wasm_weak_references_cross_through_the_exchange_and_declare_weaken(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } record Watch { target: WeakRef<Listener>; backup: optional<WeakRef<Listener>>; } interface Hub +cpp +js { keep(listener: WeakRef<Listener>): WeakRef<Listener>; watch(watch: Watch): Watch; }"
    Compiler.from_file(module(tmp_path / "hub", source, "cpp: {namespace: app::hub}, wasm: {}")).generate("wasm", tmp_path / "out")
    js = (tmp_path / "out/hub.mjs").read_text(encoding="utf-8")
    declarations = (tmp_path / "out/hub.d.mts").read_text(encoding="utf-8")

    assert 'import { PolyGlueWeakRef, receiveWeak, requireWeak, sendWeak, weakenReference } from "./support/wasm/polyglue-weak-ref.mjs";' in js
    assert "words.set(sendWeak(exchange, value.target), offset + 0);" in js and "receiveWeak(exchange, words, offset + 0, polyglueProxyListener)" in js
    assert "return weakenReference(owner.bridge, owner.retained, polyglueProxyListener);" in js
    assert "    static weaken(value: Listener): PolyGlueWeakRef<Listener>;\n}" in declarations and "    static weaken(value) {" in js


# Dart lends a weak ticket through its exchange and adopts a returned one, locks it by reading the owner as a caller, declares weaken on the call-only target, and wraps the JavaScript weak reference on the Web.
def test_dart_weak_references_cross_through_the_exchange_on_native_and_web(tmp_path):
    source = "interface Listener +cpp { static create(): Listener; hear(): int32; } record Watch { target: WeakRef<Listener>; backup: optional<WeakRef<Listener>>; } interface Hub +cpp { keep(listener: WeakRef<Listener>): WeakRef<Listener>; watch(watch: Watch): Watch; }"
    Compiler.from_file(module(tmp_path / "hub", source, "cpp: {namespace: app::hub}, dart: {web: true}")).generate("dart", tmp_path / "out")
    adapter = (tmp_path / "out/dart/lib/src/hub_listener_adapter.dart").read_text(encoding="utf-8")
    hub = (tmp_path / "out/dart/lib/src/hub_hub_adapter.dart").read_text(encoding="utf-8")
    web = (tmp_path / "out/dart/lib/src/web/hub_listener.dart").read_text(encoding="utf-8")
    watch = (tmp_path / "out/dart/lib/src/web/hub_watch.dart").read_text(encoding="utf-8")

    assert "static PolyGlueWeakRef<Listener> weaken(Listener value) => polyglueWeakenListener(value);" in adapter
    assert "PolyGlueWeakRef.receive(polyglueExchange, output, 0, (bridge, owner) => polyglueReadListener(PolyGlueExchange.caller(bridge), owner, 0))" in hub and "polyglueArg1.send(polyglueExchange, input, 0);" in hub
    assert "final weak = bridge.call(bridge.token('Listener'), 'weaken', [reference.webObject]) as JSObject;" in web
    assert "PolyGlueWeakRef.wrap(bridge, " in watch and ".jsWeak" in watch


# C and C++ hold weak tickets inside collections, results, async values and stream items, and release each one with its owner.
def test_native_targets_hold_weak_references_in_collections_results_and_async_operations(tmp_path):
    source = "enum Fault { Missing = 1 } interface Listener +cpp { hear(): int32; } record Watch { target: WeakRef<Listener>; } interface Hub +cpp { crowd(listeners: list<WeakRef<Listener>>): map<string, WeakRef<Listener>>; find(): Result<WeakRef<Listener>, Fault>; async keep(listener: WeakRef<Listener>, watches: list<Watch>): WeakRef<Listener>; async watch(): Watch; listeners(): Stream<WeakRef<Listener>>; }"
    compiler = Compiler.from_file(module(tmp_path / "hub", source, "cpp: {namespace: app::hub}"))
    compiler.generate("cpp", tmp_path / "out")
    header = read_header(tmp_path / "out/hub.h")
    cpp = read_header(tmp_path / "out/hub.hpp")

    assert "virtual ::std::map<::std::string, ::polyglue::WeakRef<::app::hub::Listener>> crowd(::std::vector<::polyglue::WeakRef<::app::hub::Listener>> listeners) = 0;" in cpp
    assert "virtual ::polyglue::Result<::polyglue::WeakRef<::app::hub::Listener>, ::app::hub::Fault> find() = 0;" in cpp
    assert "static inline void hub_list_weak_listener_owned_clear(hub_list_weak_listener_owned *value) {\n    for (uint64_t index = 0; index < value->count; ++index) {\n        polyglue_weak_clear(&value->items[index]);" in header

    # The async arguments retain the weak ticket and every ticket inside the watches, and release them when execution ends.
    assert "const polyglue_status retainStatus1 = polyglue_weak_retain(arg1, &retained1, NULL);" in header
    assert "polyglue_weak_clear(&arguments->arg1);\n    uint64_t remaining2 = UINT64_MAX;\n    polyglue_private_drop_hub_list_watch(&arguments->arg2, &remaining2);" in header
    assert "const polyglue_status status = polyglue_weak_retain(*owner, &fresh, NULL);" in header
    assert "polyglue_weak_clear(&value->target);\n    --*remaining;" in header

    # Each stream item retains its own weak ticket, which the consumer releases when it clears the event.
    assert "static inline void POLYGLUE_CALL hub_stream_weak_listener_destroy(void *data) {\n    polyglue_weak_clear((polyglue_token *)data);" in header


# Kotlin and Java type lists, maps and results of weak references with their own weak wrapper.
def test_jvm_targets_pass_weak_references_in_collections_and_results(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } interface Hub +cpp { crowd(listeners: list<WeakRef<Listener>>): map<string, WeakRef<Listener>>; find(): Result<WeakRef<Listener>, string>; }"
    compiler = Compiler.from_file(module(tmp_path / "hub", source, "kotlin: {package: app.hub.kotlin, model_source: kotlin}, java: {package: app.hub}"))
    compiler.generate("kotlin", tmp_path / "kotlin")
    compiler.generate("java", tmp_path / "java")
    kotlin = (tmp_path / "kotlin/kotlin/app/hub/kotlin/Hub.kt").read_text(encoding="utf-8")
    java = (tmp_path / "java/java/app/hub/Hub.java").read_text(encoding="utf-8")

    assert "fun `crowd`(`listeners`: kotlin.collections.List<polyglue.support.PolyGlueWeakRef<Listener>>): kotlin.collections.Map<kotlin.String, polyglue.support.PolyGlueWeakRef<Listener>>" in kotlin
    assert "fun `find`(): polyglue.support.kotlin.PolyGlueResult<polyglue.support.PolyGlueWeakRef<Listener>, kotlin.String>" in kotlin
    assert "public abstract java.util.Map<java.lang.String, polyglue.support.PolyGlueWeakRef<Listener>> crowd(java.util.List<polyglue.support.PolyGlueWeakRef<Listener>> listeners);" in java
    assert "public abstract polyglue.support.PolyGlueResult<polyglue.support.PolyGlueWeakRef<Listener>, java.lang.String> find();" in java


# An async delivery lends its result and an async implementation is lent its arguments, so every target retains the weak tickets it keeps from them.
def test_async_operations_retain_the_weak_tickets_they_lend(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } interface Hub +cpp { async keep(listener: WeakRef<Listener>): WeakRef<Listener>; } interface Ear +cpp +kotlin +swift +objc +dart +js +python +csharp { async hold(listener: WeakRef<Listener>): WeakRef<Listener>; }"
    targets = "kotlin: {package: app.hub}, swift: {}, objc: {}, dart: {}, wasm: {}, python: {}, csharp: {namespace: App.Desk}"
    compiler = Compiler.from_file(module(tmp_path / "hub", source, targets))

    for target in ("kotlin", "swift", "objc", "dart", "wasm", "python", "csharp"):
        compiler.generate(target, tmp_path / target)

    swift = (tmp_path / "swift/hub.swift").read_text(encoding="utf-8")
    objc = (tmp_path / "objc/objc/hub-hub.mm").read_text(encoding="utf-8")
    glue = {target: (tmp_path / f"{target}/hub-{target}.cpp").read_text(encoding="utf-8") for target in ("kotlin", "dart", "wasm", "python", "csharp")}

    # C# retains the ticket of each result itself while it reads the delivery, so its glue only lends it.
    retained = {target: text.count("polyglue_weak_retain(value, &retained, nullptr)") for target, text in glue.items()}
    assert retained == {"kotlin": 2, "dart": 2, "wasm": 2, "python": 2, "csharp": 0}
    assert all("PolyGlueWeakRef<global::App.Desk.Listener>.Retain(polyglueWords, 0, " in (tmp_path / f"csharp/csharp/{name}Binding.cs").read_text(encoding="utf-8") for name in ("Hub", "Ear"))
    assert "let input1: PolyGlueWeakRef<Listener> = try polyglueWeak_hub_listener(retaining: arg1)" in swift
    assert swift.count("materialize(cookie) { () throws -> PolyGlueWeakRef<Listener> in try polyglueWeak_hub_listener(retaining: value) }") == 2
    assert "value = polyglue::ObjcWeak::adopt(*result, polyglue::ObjcWeak::opener<hub_listener_table>());" in objc


# A stream event owns its item only until it is cleared, so every target retains each weak ticket it reads and lends each one it offers.
def test_streams_retain_the_weak_tickets_their_events_hold(tmp_path):
    source = "interface Listener +cpp { hear(): int32; } record Group { members: list<WeakRef<Listener>>; } interface Ear +cpp +kotlin +swift +dart +js +python { listeners(): Stream<WeakRef<Listener>>; groups(): Stream<Group>; }"
    targets = "kotlin: {package: app.hub}, swift: {}, dart: {}, wasm: {}, python: {}"
    compiler = Compiler.from_file(module(tmp_path / "hub", source, targets))

    for target in ("kotlin", "swift", "dart", "wasm", "python"):
        compiler.generate(target, tmp_path / target)

    swift = (tmp_path / "swift/hub.swift").read_text(encoding="utf-8")
    adapter = (tmp_path / "dart/dart/lib/src/hub_ear_adapter.dart").read_text(encoding="utf-8")
    glue = {target: (tmp_path / f"{target}/hub-{target}.cpp").read_text(encoding="utf-8") for target in ("kotlin", "dart", "wasm", "python")}

    assert all("polyglue_weak_retain(taken.value, &retained, nullptr)" in text for target, text in glue.items() if target != "wasm")
    assert "polyglue_weak_retain(event.value, &retained, nullptr)" in glue["wasm"]
    assert "hub_stream_weak_listener_offer(producer, value.borrow())" in swift
    assert "scalar_values.dart" not in adapter


# A record, a list or another module can hold a WeakRef to an interface no operation names weakly, so every interface with instances can be weakened in each language.
@pytest.mark.parametrize(
    ("target", "file", "declaration"),
    [
        ("swift", "hub.swift", "extension PolyGlueWeakRef where PolyGlueTarget == any {type} & Swift.Sendable {{"),
        ("java: {package: app.hub}", "java/app/hub/{type}.java", "PolyGlueWeakRef<{type}> weaken({type} value) {{"),
        ("kotlin: {package: app.hub}", "kotlin/app/hub/{type}WeakRef.kt", "public fun {type}.toWeakRef()"),
        ("dart", "dart/lib/src/hub_{name}.dart", "static PolyGlueWeakRef<{type}> weaken({type} value) => polyglueWeaken{type}(value);"),
        ("dart: {web: true}", "dart/lib/src/web/hub_{name}.dart", "static PolyGlueWeakRef<{type}> weaken({type} value) => polyglueWebWeaken{type}(value);"),
        ("wasm", "hub.d.mts", "static weaken(value: {type}): PolyGlueWeakRef<{type}>;"),
        ("csharp: {namespace: App.Hubs}", "csharp/{type}.cs", " Weaken(global::"),
    ],
)
def test_every_interface_with_instances_can_be_weakened(tmp_path, target, file, declaration):
    source = "interface Listener { hear(): int32; } record Watch { target: WeakRef<Listener>; } interface Hub { watch(watch: Watch): void; }"
    Compiler.from_file(module(tmp_path / "hub", source, target if ":" in target else f"{target}: {{}}")).generate(target.split(":")[0], tmp_path / "out")

    for interface in ("Listener", "Hub"):
        code = (tmp_path / "out" / file.format(type=interface, name=interface.lower())).read_text(encoding="utf-8")

        assert declaration.format(type=interface) in code
