from pathlib import Path

import pytest

from polyglue.compiler import Compiler

SOURCE = "interface Worker { async run(n: int32): int32; } record Crew { lead: Worker; } interface Boss { pick(): Worker; pass(worker: Worker): Worker; crew(worker: Worker): Crew; }"


def module(root: Path, targets: str) -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "main.idl").write_text(SOURCE, encoding="utf-8")
    (root / "module.yaml").write_text(f"module: {{name: crew}}\nsources: [main.idl]\ntargets: {{{targets}}}\n", encoding="utf-8")
    return root / "module.yaml"


CLIENT = "interface Client +cpp { static create(): Client; async fetch(): int32; }\n"


@pytest.mark.parametrize(
    ("target", "file", "expected"),
    [
        ("kotlin", "kotlin/shop/Client.kt", ("    suspend fun fetch(): Int\n", "external fun create(): Client")),
        ("java", "java/shop/Client.java", ("    CompletableFuture<Integer> fetch();\n", "static Client create() {")),
        ("objc", "objc/shop-client.h", ("+ (nullable ShopClient *)createWithError:", "- (void)fetchWithCompletion:")),
        ("dart", "dart/lib/src/client.dart", ("Future<int> fetch();", "static Client create() => ClientProxy.create();")),
        ("wasm", "js/shop.d.mts", ("fetch(options?: { signal?: AbortSignal | null }): Promise<number>;", "static create(): Client;")),
        ("csharp", "csharp/Client.cs", ("static Client Create() => ClientProxy.Create();", "Task<int> FetchAsync(")),
    ],
)
def test_a_static_returns_an_async_interface_the_managed_target_only_calls(tmp_path, target, file, expected):
    (tmp_path / "main.idl").write_text(CLIENT, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: shop}\nsources: [main.idl]\n", encoding="utf-8")

    Compiler.from_file(tmp_path / "module.yaml").generate(target, tmp_path / "out")
    text = (tmp_path / "out" / file).read_text(encoding="utf-8")

    assert all(item in text for item in expected)
