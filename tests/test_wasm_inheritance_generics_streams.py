from pathlib import Path

from polyglue.compiler import Compiler

EXAMPLES = Path(__file__).resolve().parents[1] / "examples"


def generate(config: Path, output: Path) -> tuple[str, str, str]:
    Compiler.from_file(config).generate("wasm", output)
    stem = next(output.glob("*-wasm.cpp")).name.removesuffix("-wasm.cpp")
    return tuple((output / name).read_text(encoding="utf-8") for name in (f"{stem}.mjs", f"{stem}.d.mts", f"{stem}-wasm.cpp"))


def module(tmp_path: Path, source: str) -> Path:
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    config = tmp_path / "module.yaml"
    config.write_text("module:\n  name: demo\nsources: [demo.idl]\ntargets:\n  wasm: {}\n", encoding="utf-8")
    return config


def test_wasm_derived_interfaces_call_inherited_operations_and_cast_down_through_advertised_views(tmp_path):
    js, types, cpp = generate(EXAMPLES / "native-inheritance/module.yaml", tmp_path / "bundle")

    # A derived provider table embeds its base tables, and its own entries dispatch from the root interface's operations to its own.
    assert "{ {::polyglue::abi::abiVersion, sizeof(zoo_animal_table)}, { {::polyglue::abi::abiVersion, sizeof(zoo_resident_table)}, provideZooDogZooResidentName }, provideZooDogZooAnimalLegs }," in cpp
    assert "return polyglue_provider_supports(token, zoo_dog_contract(), sizeof(zoo_dog_table), nullptr);" in cpp
    # Each interface is a class whose references are instances of it and of its bases, so the prototypes link once every class exists.
    assert 'export class Dog {\n    static [polyglueServiceKey] = globalThis.Object.freeze({ name: "Dog", identity: "zoo.Dog", suffix: "zoo_dog", dispatch: polyglueDispatchDog, proxy: polyglueProxyDog, bridge: polyglueModuleBridge });\n' in js
    assert '        if (new.target === Dog) {\n            throw new globalThis.TypeError("Dog is an interface: implement it in a class or receive it from a PolyGlue call");' in js
    assert "    static cast(value) {\n        return polyglueCastDog(value);\n    }\n}" in js
    assert "const proxy = globalThis.Object.freeze(globalThis.Object.assign(globalThis.Object.create(Dog.prototype), {" in js
    assert "globalThis.Object.setPrototypeOf(Animal.prototype, Resident.prototype);\nglobalThis.Object.freeze(Animal.prototype);\nglobalThis.Object.freeze(Animal);\nglobalThis.Object.setPrototypeOf(Dog.prototype, Animal.prototype);" in js
    assert "export declare abstract class Dog {\n    static readonly [serviceBrand]?: Dog;\n    static readonly [implementableBrand]: true;\n" in types and "    static cast(value: Resident | null | undefined): Dog | null;" in types
    assert 'return owner.bridge.supports("_polyglue_wasm_supports_zoo_dog", owner.retained) ? polyglueProxyDog(owner.bridge, owner.retained) : null;' in js
    assert 'return typeof value.name === "function" && typeof value.legs === "function" && typeof value.bark === "function" && typeof value.formalName === "function" ? value : null;' in js
    # A derived interface JavaScript implements is declared under every base, so a JavaScript object passed as a base of any module binds as the most derived interface it has every operation of.
    assert 'declareDescendant("zoo.Resident", globalThis.Object.freeze({ depth: 2, accepts: (value) => typeof value?.name === "function" && typeof value?.legs === "function" && typeof value?.bark === "function" && typeof value?.formalName === "function",' in js
    assert 'lend: (bridge, value) => bridge.lend("_polyglue_wasm_lend_zoo_dog", polyglueDispatchDog(bridge, value)) }));' in js
    assert '"_polyglue_wasm_invoke_zoo_resident_name"' in js.split("function polyglueProxyDog(")[1].split("function polyglueAdoptDog(")[0]
    assert "export interface Dog extends Animal {" in types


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
    assert "users(page: number): PageUser;" in types


def test_wasm_cancellation_tokens_are_abort_signals_in_both_directions(tmp_path):
    js, types, cpp = generate(EXAMPLES / "native-cancellation/module.yaml", tmp_path / "bundle")

    assert "probe(size: number, cancellation: globalThis.AbortSignal): number;" in types
    assert "input.set(polyglueExchange.bridge.cancellation(polyglueArg2, polyglueExchange.lent), 1);" in js
    assert "polyglueExchange.bridge.observeCancellation(input.subarray(1, 1 + 4), polyglueExchange.lent)" in js
    # The declared token also cancels the caller's async operation.
    assert "const auto started = downloads_downloader_download_observing(context, token, argument2, argument1, argument2, &operation);" in cpp
    assert "argument2 = ::polyglue::abi::Token{" in cpp


def test_wasm_streams_are_async_iterables_backed_by_typed_take_and_offer_exports(tmp_path):
    js, types, cpp = generate(EXAMPLES / "native-streams/module.yaml", tmp_path / "bundle")

    assert "readings(count: number): globalThis.AsyncIterable<Reading>;" in types
    assert 'return bridge.stream(words.subarray(offset, offset + 4), "_polyglue_wasm_take_telemetry_stream_reading", 4, false, (output, outputValues) => polyglueReadReading(output, 0));' in js
    assert 'return bridge.produce(value, "_polyglue_wasm_offer_telemetry_stream_int64",' in js
    assert 'extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_take_telemetry_stream_reading(std::uint32_t subscription, std::uint32_t header, std::uint32_t result, std::uint32_t outputHandle) {' in cpp
    assert "return telemetry_stream_unit_offer(token, value);" in cpp
    # A caller owns the stream source it receives, so the glue never clears it.
    assert "polyglue_token_clear" not in cpp


def test_wasm_buffers_lend_polyglue_data_for_one_call_and_adopt_returned_data_refs(tmp_path):
    js, types, cpp = generate(EXAMPLES / "wasm/advanced/module.yaml", tmp_path / "bundle")
    invert = cpp.split("polyglue_wasm_invoke_advanced_darkroom_invert(")[1].split("\n}\n")[0]
    kept = cpp.split("polyglue_wasm_invoke_advanced_darkroom_kept(")[1].split("\n}\n")[0]

    # A view is a scoped lease on the DataRef JavaScript lent, and a returned DataRef is never cleared, because JavaScript adopts it.
    assert "polyglue::detail::DataLease::write(argument1, [&](::polyglue::abi::MutableBytesView view1) noexcept {" in invert
    assert "return advanced_darkroom_invert(token, view1, details);" in invert
    assert "owned(&value" not in kept
    assert "input.set(lendData(bridge, polyglueArg1), 0);" in js
    assert "(output, outputValues) => receiveData(polyglueExchange, output, 0));" in js
    assert 'import { PolyGlueData, borrowData, lendData, receiveData, requireData, sendData } from "./support/wasm/polyglue-data.mjs";' in js
    assert "    checksum(photo: PolyGlueData): number;" in types


def test_wasm_streams_of_interface_references_lend_offered_items_and_adopt_taken_ones(tmp_path):
    js, _, cpp = generate(module(tmp_path, "interface Hook { run(): void; } interface Feed { hooks(): Stream<Hook>; }"), tmp_path / "bundle")
    producer = js.split("function polyglueProduceDemoStreamHook(")[1].split("\n}\n")[0]

    # A taken reference outlives its cleared event, and JavaScript adopts it like a call result.
    assert "polyglue_provider_retain(event.value, &retained, nullptr)" in cpp
    assert "polyglueReadHook({ bridge, implementation: false, lent: [] }, output, 0)" in js
    # An offered item lends its reference only until native code copies it.
    assert "input.set(polyglueWriteHook(polyglueExchange, item), 0);" in producer
    assert "return release;" in producer
