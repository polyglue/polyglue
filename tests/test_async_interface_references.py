from pathlib import Path

import pytest
from native_headers import read_header

from polyglue.compiler import Compiler

SOURCE = "interface Worker { async run(n: int32): int32; } record Crew { lead: Worker; } interface Boss { pick(): Worker; pass(worker: Worker): Worker; crew(worker: Worker): Crew; }"


def module(root: Path, targets: str) -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "main.idl").write_text(SOURCE, encoding="utf-8")
    (root / "module.yaml").write_text(f"module: {{name: crew}}\nsources: [main.idl]\ntargets: {{{targets}}}\n", encoding="utf-8")
    return root / "module.yaml"


def test_cpp_references_interfaces_with_async_operations_through_an_async_proxy(tmp_path):
    Compiler.from_file(module(tmp_path / "crew", "cpp: {namespace: app::crew}")).generate("cpp", tmp_path / "out")
    cpp = read_header(tmp_path / "out/crew.hpp")
    header = read_header(tmp_path / "out/crew.h")

    assert "virtual ::std::shared_ptr<Worker> pick() = 0;" in cpp
    assert "static ::std::shared_ptr<Worker> wrap(::std::shared_ptr<Provider> provider);" in cpp
    assert "class WorkerProxy final : public ::app::crew::Worker, public ::polyglue::detail::ProviderProxy {" in cpp
    assert "return ::std::make_shared<WorkerProxy>(owner);" in cpp
    assert "polyglue_token lead;" in header


def test_dart_receives_its_own_implementations_back_as_the_same_object(tmp_path):
    Compiler.from_file(module(tmp_path / "crew", "dart: {}")).generate("dart", tmp_path / "out")

    adapter = (tmp_path / "out/dart/lib/src/crew_worker_adapter.dart").read_text(encoding="utf-8")
    bindings = (tmp_path / "out/crew-dart.cpp").read_text(encoding="utf-8")

    assert "if (bridge.implementationOf(owner, 'polyglue_dart_own_crew_worker') case final Worker own) {" in adapter
    assert "return _WorkerProxy(bridge, owner);" in adapter
    assert "polyglue_dart_own_crew_worker(const polyglue::dart::Attachment* attachment, const polyglue_token* owner, std::uint32_t* key)" in bindings


CLIENT = "interface Client +cpp { static create(): Client; async fetch(): int32; }\n"


@pytest.mark.parametrize(
    ("target", "file", "expected"),
    [
        ("kotlin", "kotlin/shop/Client.kt", ("suspend fun `fetch`(): kotlin.Int", "public fun `create`(): Client = ClientBinding.`create`()")),
        ("java", "java/shop/Client.java", ("public abstract java.util.concurrent.CompletableFuture<java.lang.Integer> fetch();", "public static Client create() {")),
        ("objc", "objc/shop-client.h", ("+ (nullable ShopClient *)createWithError:", "- (void)fetchWithCompletion:")),
        ("dart", "dart/lib/src/shop_client_adapter.dart", ("import 'dart:ffi';", "static Client create() => polyglueStaticClientCreate();", "Client polyglueReadClient(PolyGlueExchange exchange, Pointer<Uint64> words, int offset) {")),
        ("wasm", "shop.d.mts", ("fetch(): globalThis.Promise<number>;", "create(): Client & { release(): void };")),
        ("csharp", "csharp/Client.cs", ("public static Client Create() => ClientBinding.Create();", "public global::System.Threading.Tasks.Task<int> FetchAsync(")),
    ],
)
def test_a_static_returns_an_async_interface_the_managed_target_only_calls(tmp_path, target, file, expected):
    (tmp_path / "main.idl").write_text(CLIENT, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: shop}\nsources: [main.idl]\n", encoding="utf-8")

    Compiler.from_file(tmp_path / "module.yaml").generate(target, tmp_path / "out")
    text = (tmp_path / "out" / file).read_text(encoding="utf-8")

    assert all(item in text for item in expected)


def test_python_awaits_the_async_interface_a_static_returns(tmp_path):
    (tmp_path / "main.idl").write_text(CLIENT, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: shop}\nsources: [main.idl]\n", encoding="utf-8")

    Compiler.from_file(tmp_path / "module.yaml").generate("python", tmp_path / "out")
    bindings = (tmp_path / "out/python/shop/bindings.py").read_text(encoding="utf-8")
    glue = (tmp_path / "out/shop-python.cpp").read_text(encoding="utf-8")

    assert "    async def fetch(self) -> int:" in bindings
    assert "call = polyglue_async_call.AsyncCall(lambda words, values: " in bindings
    assert "polyglue_native().start_shop_client_fetch(self.polyglue_token, words, values, call.token.polyglue_token, call)" in bindings
    assert '{"start_shop_client_fetch", Module::startShopClientFetch, METH_VARARGS, nullptr},' in glue
