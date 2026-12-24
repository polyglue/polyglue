import re
from pathlib import Path

import pytest

from polyglue.compiler import Compiler

ROOT = Path(__file__).resolve().parents[1]


def generate(tmp_path: Path, config: Path, target: str) -> Path:
    bundle = tmp_path / target
    Compiler.from_file(config).generate(target, bundle)
    return bundle


def integration(bundle: Path) -> str:
    return (bundle / "polyglue-integration.cmake").read_text(encoding="utf-8")


# One app binary links the glue of every language, and the linker keeps one of two classes with the same qualified name.
@pytest.mark.parametrize("target", ["csharp", "dart", "java", "kotlin", "python", "wasm"])
def test_the_glue_of_each_language_has_its_own_namespace(tmp_path, target):
    config = tmp_path / "module.yaml"
    config.write_text(f"module:\n  name: shop\nsources: [shop.idl]\ntargets:\n  {target}: {{}}\n", encoding="utf-8")
    (tmp_path / "shop.idl").write_text("interface Cart { add(price: int32): int32; }\n", encoding="utf-8")
    bundle = generate(tmp_path, config, target)
    glue = "\n".join(path.read_text(encoding="utf-8") for path in bundle.glob("*.cpp"))

    assert re.findall(r"^namespace (shop::detail\S*) \{$", glue, re.MULTILINE) == [f"shop::detail::{target}"]


def test_a_native_bundle_attaches_its_sources_and_only_the_support_it_needs(tmp_path):
    cpp = integration(generate(tmp_path, ROOT / "examples/native-integration/module.yaml", "cpp"))
    c = integration(generate(tmp_path, ROOT / "examples/native-uuid/module.yaml", "c"))

    assert 'include("${CMAKE_CURRENT_LIST_DIR}/support/cmake/support-lib.cmake")' in cpp
    assert "polyglue_register_bundle(tally cpp COMPONENTS cpp)" in cpp
    assert "function(polyglue_bundle_cpp_tally target)" in cpp
    assert "function(polyglue_attach_tally target)\n    polyglue_link_module(${target} tally)\n" in cpp
    assert "    polyglue_link_support(${target} COMPONENTS cpp)" in cpp
    assert 'target_sources(${target} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/tally.cpp")' in cpp
    assert "    polyglue_attach_tally(${target})" in cpp
    assert "COMPONENTS c)" in c
    assert "target_sources" not in c
    assert "-fobjc-arc" not in c


# A module picks the end of polyglue_attach_<module>, so no helper may start like it. A module called support or binary would replace that helper.
def test_no_module_name_replaces_a_function_of_the_support():
    helpers = re.findall(r"^function\((\w+)", (ROOT / "support/cmake/support-lib.cmake").read_text(encoding="utf-8"), re.MULTILINE)

    assert "polyglue_link_module" in helpers
    assert not [name for name in helpers if name.startswith("polyglue_attach_")]


def test_each_bridge_selects_its_component_and_swift_has_no_integration_file(tmp_path):
    config = ROOT / "examples/greetings/module.yaml"
    kotlin = integration(generate(tmp_path, config, "kotlin"))
    dart = integration(generate(tmp_path, config, "dart"))
    wasm = integration(generate(tmp_path, config, "wasm"))
    objc = integration(generate(tmp_path, config, "objc"))
    swift = generate(tmp_path, config, "swift")

    assert "COMPONENTS jni)" in kotlin and "/greetings-kotlin.cpp" in kotlin
    assert "COMPONENTS dart)" in dart and "/greetings-dart.cpp" in dart
    assert "COMPONENTS wasm)" in wasm and "/greetings-wasm.cpp" in wasm
    assert "COMPONENTS objc)" in objc
    assert 'target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/objc")' in objc
    assert "PROPERTIES COMPILE_OPTIONS -fobjc-arc)" in objc
    assert not (swift / "polyglue-integration.cmake").exists()


def test_a_prefixed_header_is_reached_from_the_include_folder(tmp_path):
    module = tmp_path / "module.yaml"
    (tmp_path / "shop.idl").write_text("record Item { id: int32; }\n", encoding="utf-8")
    module.write_text("module:\n  name: shop\nsources: [shop.idl]\ntargets:\n  c:\n    include_prefix: shop\n", encoding="utf-8")

    text = integration(generate(tmp_path, module, "c"))

    assert 'target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/include")' in text
    assert 'target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")' in text
