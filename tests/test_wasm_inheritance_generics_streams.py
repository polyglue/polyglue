from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLES = Path(__file__).resolve().parents[1] / "examples"


def generate(config: Path, output: Path) -> tuple[str, str, str]:
    Compiler.from_file(config).generate("wasm", output)
    return tuple((output / f"polyglue-wasm.{extension}").read_text(encoding="utf-8") for extension in ("mjs", "d.mts", "cpp"))


def module(tmp_path: Path, source: str) -> Path:
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    config = tmp_path / "module.yaml"
    config.write_text("module:\n  name: demo\nsources: [demo.idl]\ntargets:\n  wasm: {}\n", encoding="utf-8")
    return config


def test_wasm_derived_interfaces_call_inherited_operations_and_cast_down_through_advertised_views(tmp_path):
    js, types, cpp = generate(EXAMPLES / "native-inheritance/module.yaml", tmp_path / "bundle")

    # A derived provider table embeds its base tables, and its own entries dispatch from the root interface's operations to its own.
    assert "{ {POLYGLUE_ABI_VERSION, sizeof(polyglue_zoo_interface_animal_table)}, { {POLYGLUE_ABI_VERSION, sizeof(polyglue_zoo_interface_named_table)}, providePolyglueZooInterfaceDogPolyglueZooCallNamedName }, providePolyglueZooInterfaceDogPolyglueZooCallAnimalLegs }," in cpp
    assert "return polyglue_provider_supports(token, polyglue_zoo_interface_dog_contract(), sizeof(polyglue_zoo_interface_dog_table));" in cpp
    assert 'export const Dog = globalThis.Object.freeze({ name: "Dog", cast: (value) => polyglueCastDog(value) });' in js
    assert 'return owner.bridge.supports("_polyglue_wasm_supports_polyglue_zoo_interface_dog", owner.retained) ? polyglueProxyDog(owner.bridge, owner.retained) : null;' in js
    assert 'return typeof value.name === "function" && typeof value.legs === "function" && typeof value.bark === "function" ? value : null;' in js
    assert '"_polyglue_wasm_invoke_polyglue_zoo_call_named_name"' in js.split("function polyglueProxyDog(")[1].split("function polyglueAdoptDog(")[0]
    assert "export interface Dog extends Animal {" in types
    assert "export declare const Dog: ServiceType<Dog> & { cast(value: Named | null | undefined): Dog | null };" in types.replace("ImplementableServiceType", "ServiceType")


def test_wasm_generic_instances_become_concrete_classes_with_specialize_aliases(tmp_path):
    js, types, cpp = generate(EXAMPLES / "native-generics/module.yaml", tmp_path / "bundle")

    # The C++ glue keeps the C++ names, and only the script side renames the instances.
    assert "Page" not in cpp.split("namespace directory::detail")[0]
    assert "export class PageUser {" in js
    assert "export class PagePageInt32 {" in js
    assert "export const UserPage = PageUser;" in js
    assert "export type UserPage = PageUser;" in types
    assert "export declare const UserPage: typeof PageUser;" in types
    assert "Page<" not in js
    assert "users(polyglueArg1: number): PageUser;" in types


def test_wasm_cancellation_tokens_are_abort_signals_in_both_directions(tmp_path):
    js, types, cpp = generate(EXAMPLES / "native-cancellation/module.yaml", tmp_path / "bundle")

    assert "probe(polyglueArg1: number, polyglueArg2: globalThis.AbortSignal): number;" in types
    assert "input.set(polyglueExchange.bridge.cancellation(polyglueArg2, polyglueExchange.lent), 1);" in js
    assert "polyglueExchange.bridge.observeCancellation(input.subarray(1, 1 + 4), polyglueExchange.lent)" in js
    # The declared token also cancels the caller's async operation.
    assert "const auto started = polyglue_downloads_async_downloader_download_observing(context, token, argument2, argument1, argument2, &operation);" in cpp
    assert "argument2 = polyglue_token{" in cpp


def test_wasm_streams_are_async_iterables_backed_by_typed_take_and_offer_exports(tmp_path):
    js, types, cpp = generate(EXAMPLES / "native-streams/module.yaml", tmp_path / "bundle")

    assert "readings(polyglueArg1: number): globalThis.AsyncIterable<Reading>;" in types
    assert 'return bridge.stream(words.subarray(offset, offset + 4), "_polyglue_wasm_take_polyglue_telemetry_stream_value_reading", 4, false, (output, outputValues) => polyglueReadReading(output, 0));' in js
    assert 'return bridge.produce(value, "_polyglue_wasm_offer_polyglue_telemetry_stream_int64",' in js
    assert 'extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_take_polyglue_telemetry_stream_value_reading(std::uint32_t subscription, std::uint32_t header, std::uint32_t result, std::uint32_t outputHandle) {' in cpp
    assert "return polyglue_telemetry_stream_enum_unit_offer(token, value);" in cpp
    # A caller owns the stream source it receives, so the glue never clears it.
    assert "polyglue_token_clear" not in cpp


@pytest.mark.parametrize(
    ("source", "message"), [("interface Feed { names(): Stream<string>; }", "JavaScript streams carry scalars, enums, flags, uuids and records of them"), ("interface Feed { async values(): int32; } interface Child : Feed { more(): int32; }", "Inheritance of interfaces with async operations is not implemented")]
)
def test_wasm_rejects_stream_elements_and_inheritance_it_cannot_carry(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message):
        generate(module(tmp_path, source), tmp_path / "bundle")
