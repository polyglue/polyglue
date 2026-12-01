import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def module(tmp_path, source: str) -> Compiler:
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


def test_kotlin_sets_and_maps_cross_as_packed_entries_and_reject_repeated_keys(tmp_path):
    source = "enum Kind { Tool = 1, Part = 2 } record Item { name: string; count: int32; } record Shelf { labels: set<string>; stock: map<string, Item>; } interface Service { kinds(values: set<Kind>): set<Kind>; groups(values: map<string, set<uint64>>): map<string, set<uint64>>; shelf(value: Shelf): optional<set<string>>; }"
    output = tmp_path / "bundle"
    paths = module(tmp_path, source).generate("kotlin", output)
    keyed = (output / "kotlin/polyglue/generated/demo/_polyglue-keyed.kt").read_text(encoding="utf-8")
    interface = (output / "kotlin/polyglue/generated/demo/Service.kt").read_text(encoding="utf-8")
    shim = (output / "polyglue-kotlin.cpp").read_text(encoding="utf-8")

    assert "kotlin/polyglue/generated/demo/_polyglue-keyed.kt" in paths
    assert "fun `groups`(`values`: kotlin.collections.Map<kotlin.String, kotlin.collections.Set<kotlin.ULong>>): kotlin.collections.Map<kotlin.String, kotlin.collections.Set<kotlin.ULong>>" in interface
    assert "fun `kinds`(`values`: kotlin.collections.Set<Kind>): kotlin.collections.Set<Kind>" in interface
    assert "if (!items.add(Kind.fromRawValue(words[0].toInt()))) throw polyglue.support.PolyGlueRuntimeError(polyglue.support.PolyGlueStatus.InvalidDescriptor)" in keyed
    assert "if (items.containsKey(key)) throw polyglue.support.PolyGlueRuntimeError(polyglue.support.PolyGlueStatus.InvalidDescriptor)" in keyed
    assert "bytes[1] = polyglueWrite_polyglue_demo_set_uint64(entry.value, failure)" in keyed
    assert "return java.util.Collections.unmodifiableMap(items)" in keyed and "return java.util.Collections.unmodifiableSet(items)" in keyed
    assert "        reader.words()\n        val bytes = reader.bytes()" in keyed
    assert "return polyglue_jni::RecordLists::read<polyglue_demo_map_6_string_set_uint64_entry>(references, index, snapshot, invalid, 2, slots.data(), slots.size(), read, value.items, value.count);" in shim
    assert "const auto decoded = WordBridge::readPolyglueDemoSetUint64(values, 1, lists, invalid, item.value);" in shim
    assert "#include <polyglue/jni-record-lists.hpp>" in shim


def test_kotlin_rejects_maps_whose_values_hold_references(tmp_path):
    source = "interface Reader +cpp { name(): string; } interface Service { run(values: map<string, Reader>): int32; }"

    with pytest.raises(SemanticError, match="Kotlin maps whose values hold interface references are not implemented"):
        module(tmp_path, source).validate("kotlin")


def test_kotlin_emits_overloads_that_stay_distinct_after_jvm_erasure(tmp_path):
    source = "enum Kind { Tool = 1 } interface Service +cpp { static make(id: int32): Service; static make(name: string): Service; find(id: int32): string; find(id: optional<int32>): string; find(name: string): string; find(kind: Kind, limit: optional<int32>): string; }"
    output = tmp_path / "bundle"
    module(tmp_path, source).generate("kotlin", output)
    interface = (output / "kotlin/polyglue/generated/demo/Service.kt").read_text(encoding="utf-8")
    binding = (output / "kotlin/polyglue/generated/demo/ServiceBinding.kt").read_text(encoding="utf-8")

    assert "fun `find`(`id`: kotlin.Int): kotlin.String" in interface
    assert "fun `find`(`id`: kotlin.Int?): kotlin.String" in interface
    assert "fun `find`(`name`: kotlin.String): kotlin.String" in interface
    assert "public fun `make`(`name`: kotlin.String): Service = ServiceBinding.`make`(`name`)" in interface
    assert "nativeInvoke(owner.borrow(), 3, polyglueInput" in binding


@pytest.mark.parametrize(
    "source",
    [
        "interface Service { find(values: list<int32>): int32; find(values: list<string>): int32; }",
        "interface Service { find(values: map<string, int32>): int32; find(values: map<int32, int32>): int32; }",
        "interface Service { find(values: set<int32>): int32; find(values: set<string>): int32; }",
        "interface Service +cpp { static make(id: uint32): Service; static make(id: optional<uint32>): Service; run(): void; }",
    ],
)
def test_kotlin_rejects_overloads_with_the_same_jvm_erasure(tmp_path, source):
    with pytest.raises(SemanticError, match="erase to the same JVM signature"):
        module(tmp_path, source).generate("kotlin", tmp_path / "bundle")


def test_kotlin_support_names_and_helper_names_stay_free_for_module_types(tmp_path):
    source = "record ServiceRegistry { size: int32; } record PolyGlueProvider { size: int32; } record FieldValue { value: int32; } record PolyGlueValue { value: int32; } record StoreBinding { label: string; } record StorePolyGlueBinding { label: string; } interface Store { put(registry: ServiceRegistry, provider: PolyGlueProvider, binding: StoreBinding): FieldValue; }"
    output = tmp_path / "bundle"
    paths = module(tmp_path, source).generate("kotlin", output)
    binding = (output / "kotlin/polyglue/generated/demo/StorePolyGlueBinding3.kt").read_text(encoding="utf-8")
    registry = (output / "kotlin/polyglue/generated/demo/StoreRegistry.kt").read_text(encoding="utf-8")
    shim = (output / "polyglue-kotlin.cpp").read_text(encoding="utf-8")

    assert "kotlin/polyglue/generated/demo/StoreBinding.kt" in paths and "kotlin/polyglue/generated/demo/StorePolyGlueBinding.kt" in paths
    assert "internal object StorePolyGlueBinding3 {" in binding
    assert "import " not in binding and "import polyglue.support" not in registry
    assert "public fun polyglue.support.ServiceRegistry.get(type: kotlin.reflect.KClass<Store>): Store = StorePolyGlueBinding3.get()" in registry
    assert "Java_polyglue_generated_demo_StorePolyGlueBinding3_nativeInvoke" in shim


def test_cpp_overloads_on_sets_and_maps_differ_by_their_key_and_value_types(tmp_path):
    source = "interface Service { find(values: set<int32>): int32; find(values: set<string>): int32; find(values: map<int32, string>): int32; }"
    output = tmp_path / "bundle"
    module(tmp_path, source).generate("cpp", output)
    header = (output / "polyglue-native.hpp").read_text(encoding="utf-8")

    assert "virtual int32_t find(::std::set<int32_t> values) = 0;" in header
    assert "virtual int32_t find(::std::set<::std::string> values) = 0;" in header
    assert "virtual int32_t find(::std::map<int32_t, ::std::string> values) = 0;" in header
