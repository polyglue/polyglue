from pathlib import Path

import pytest

from polyglue.cli import main
from polyglue.compiler import Compiler
from polyglue.config_yaml import read_config_yaml
from polyglue.semantic_error import SemanticError
from polyglue.source_config import analyze_source_config, load_source_config


def write_config(path: Path, text: str) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")
    return path


def test_loads_project_and_standalone_modules_with_pinned_relative_dependencies(tmp_path):
    project = write_config(tmp_path / "polyglue.yaml", "project: {name: application, version: 1.0.0}\nmodules: [consumer/module.yaml, shared/module.yaml, consumer/module.yaml]\n")
    consumer = write_config(tmp_path / "consumer/module.yaml", "module: {name: application.consumer}\nsources: &inputs ['source/*.idl']\nexcludes: [source/excluded.idl]\ndependencies:\n  arbitrary_alias: {path: ../shared/module.yaml, version: 2.0.0}\n  second_alias: {path: ../shared/module.yaml}\n")
    write_config(tmp_path / "consumer/source/service.idl", "import shared.Message; record Service { message: Message; }")
    write_config(tmp_path / "consumer/source/excluded.idl", "This is deliberately invalid.")
    write_config(tmp_path / "shared/module.yaml", "module: {name: shared, version: 2.0.0}")
    write_config(tmp_path / "shared/idl/shared.idl", "record Message {}")

    project_result = analyze_source_config(project)
    standalone_result = analyze_source_config(consumer)

    assert list(project_result.symbols) == [("application", "consumer", "Service"), ("shared", "Message")]
    assert standalone_result == project_result


def test_loads_project_module_paths_through_bounded_yaml_alias(tmp_path):
    project = write_config(tmp_path / "polyglue.yaml", "project: {name: &module_name module.yaml}\nmodules: [*module_name]\n")
    write_config(tmp_path / "module.yaml", "module: {name: alias_example}")
    write_config(tmp_path / "idl/main.idl", "record Record {}")

    assert list(analyze_source_config(project).symbols) == [("alias_example", "Record")]


@pytest.mark.parametrize(
    ("text", "message"),
    [
        ("[]", "module configuration must be a mapping"),
        ("module: {name: sample}\ntargets: {unknown: {}}", "unsupported targets keys: unknown"),
        ("module: {name: sample}\ntargets: {kotlin: {unknown: pkg}}", "unsupported targets.kotlin keys: unknown"),
        ('module: {name: sample}\ntargets: {kotlin: {package: ""}}', "targets.kotlin.package must be a nonempty string"),
        ("module: {name: sample}\ntargets: {kotlin: {package: com..sample}}", "Invalid targets.kotlin.package"),
        ("module: {name: sample}\ntargets: {kotlin: {package: kotlin.sample}}", "Invalid targets.kotlin.package"),
        ("module: {name: sample}\ntargets: {cpp: {namespace: std::sample}}", "Invalid targets.cpp.namespace"),
        ('module: {name: sample}\ntargets: {cpp: {namespace: "sample::"}}', "Invalid targets.cpp.namespace"),
        ("module: {name: sample}\ntargets: {cpp: {namespace: sample::under__score}}", "Invalid targets.cpp.namespace"),
        ("module: {name: sample}\ntargets: {cpp: {namespace: sample::char32_t}}", "Invalid targets.cpp.namespace"),
        ("module: {name: sample}\ntargets: {objc: {module: App.Sample}}", "Invalid targets.objc.module"),
        ("module: {name: sample}\ntargets: {objc: {module: class}}", "Invalid targets.objc.module"),
        ("module: {name: sample}\ntargets: {objc: {prefix: [AC]}}", "must be an Objective-C identifier prefix"),
        ("module: {name: sample}\ntargets: {objc: {prefix: AC-}}", "must be an Objective-C identifier prefix"),
        ("module: {name: sample}\ntargets: {objc: {prefix: AC__}}", "must be an Objective-C identifier prefix"),
        ("module: {name: sample}\ntargets: {swift: {prefix: App}}", "unsupported targets.swift keys: prefix"),
        ("module: {name: sample}\ntargets: {c: {prefix: App}}", "Invalid targets.c.prefix"),
        ("module: {name: sample}\ntargets: {c: {prefix: polyglue}}", "Invalid targets.c.prefix"),
        ("module: {name: sample}\ntargets: {dart: {package: Sample}}", "Invalid targets.dart.package"),
        ("module: {name: sample}\ntargets: {wasm: {output: ../outside}}", "targets.wasm.output must be a relative path"),
        ("module: {name: sample}\ntargets: {wasm: {output: /tmp/out}}", "targets.wasm.output must be a relative path"),
        ("module: {name: sample}\ntargets: {wasm: {output: 'out/./wasm'}}", "targets.wasm.output must be a relative path"),
        ("module: []", "module must be a mapping"),
        ("module: {name: ''}", "module.name must be a nonempty string"),
        ("module: {name: 'bad-name'}", "Invalid module name"),
        ("module: {name: int32}", "Invalid module name"),
        ("module: {name: app.record}", "Invalid module name"),
        ("module: {name: sample, version: next}", "Version must use MAJOR.MINOR.PATCH"),
        ("module: {name: sample, binary: Shop}", "Invalid app binary name: Shop"),
        ("module: {name: sample, binary: shop_}", "Invalid app binary name: shop_"),
        ("project: {binary: shop-app}\nmodules: [missing.yaml]", "Invalid app binary name: shop-app"),
        ("module: {name: sample}\nsources: idl/main.idl", "sources must be a list"),
        ("module: {name: sample}\nsources: [[]]", "sources must be a nonempty string"),
        ('module: {name: sample}\nsources: ["invalid\\0path"]', "sources must be a nonempty string"),
        ("module: {name: sample}\ndependencies: {other: {path: missing.yaml, mode: prebuilt}}", "Unknown or unsupported dependencies.other keys: mode"),
        ("module: {name: sample}\ndependencies: {other: {path: missing.yaml}}", "Cannot resolve the configuration file"),
        ("modules: []", "Select at least one source module"),
        ("modules: [missing.yaml]", "Cannot resolve the configuration file"),
        ("modules: [.]", "Configuration must be a regular file"),
    ],
)
def test_rejects_invalid_or_unsupported_source_manifest(tmp_path, text, message):
    config = write_config(tmp_path / "module.yaml", text)

    with pytest.raises(SemanticError, match=message) as raised:
        analyze_source_config(config)

    assert raised.value.code.startswith("CONFIG_")


def test_module_name_defaults_to_manifest_directory(tmp_path):
    config = write_config(tmp_path / "user-profile/module.yaml", "sources: [main.idl]")
    write_config(tmp_path / "user-profile/main.idl", "record Profile {}")

    assert list(analyze_source_config(config).symbols) == [("user_profile", "Profile")]


@pytest.mark.parametrize("directory", ["record", "2fa"])
def test_rejects_invalid_module_name_derived_from_directory(tmp_path, directory):
    config = write_config(tmp_path / directory / "module.yaml", "module: {version: 1.0.0}")

    with pytest.raises(SemanticError, match="Set module.name") as raised:
        analyze_source_config(config)

    assert raised.value.code.startswith("CONFIG_")


def test_target_blocks_declare_targets_settings_and_outputs(tmp_path):
    text = "module: {name: sample}\ntargets:\n  c: {prefix: app_core, output: native/c}\n  swift: {}\n  dart: {package: app_sample}\n  objc: {prefix: ''}"
    config = write_config(tmp_path / "module.yaml", text)
    _, manifests, roots = load_source_config(config)
    manifest = manifests[roots[0]]

    assert manifest.targets == ("c", "swift", "dart", "objc")
    assert (manifest.output("c"), manifest.output("swift")) == ("native/c", "generated")
    assert (manifest.c_prefix, manifest.dart_package, manifest.objc_prefix, manifest.cpp_namespace) == ("app_core", "app_sample", "", None)


def test_rejects_duplicate_logical_module_owners(tmp_path):
    config = write_config(tmp_path / "polyglue.yaml", "modules: [module.yaml, duplicate.yaml]")
    write_config(tmp_path / "module.yaml", "module: {name: shared}")
    second = write_config(tmp_path / "duplicate.yaml", "module: {name: shared}")

    with pytest.raises(SemanticError, match="Module shared also belongs to") as raised:
        analyze_source_config(config)

    assert raised.value.span.source_name == second.as_posix()


def test_rejects_mismatched_dependency_version_and_source_cycle(tmp_path):
    config = write_config(tmp_path / "module.yaml", "module: {name: root}\ndependencies: {child: {path: child.yaml, version: 1.0.0}}")
    child = write_config(tmp_path / "child.yaml", "module: {name: child}")

    with pytest.raises(SemanticError, match="requires version 1.0.0; found unversioned"):
        analyze_source_config(config)

    write_config(child, "module: {name: child, version: 1.0.0}\ndependencies: {root: {path: module.yaml}}")

    with pytest.raises(SemanticError, match="Module dependency cycle") as raised:
        analyze_source_config(config)

    assert raised.value.code == "DEPENDENCY_CYCLE"


def test_limits_number_of_distinct_manifests(tmp_path):
    paths = [f"module{index}.yaml" for index in range(257)]
    project = write_config(tmp_path / "polyglue.yaml", f"modules: [{', '.join(paths)}]")

    for index, path in enumerate(paths):
        write_config(tmp_path / path, f"module: {{name: m{index}}}")

    with pytest.raises(SemanticError, match="source module limit"):
        analyze_source_config(project)


@pytest.mark.parametrize(
    ("content", "message"),
    [
        (b"\xff", "valid UTF-8"),
        (b"\x00", "invalid YAML character"),
        (b"module: [", "expected the node content"),
        (b"source: *unknown", "undefined alias"),
        (b"module: !!python/object:object {}", "Unsupported YAML value type"),
        (b"module: 1.5", "Unsupported YAML value type"),
        (b"module: yes", "Use true, false or null instead of 'yes'"),
        (b"module: 0x10", "Integers use at most 18 plain decimal digits: 0x10"),
        (b"module: 1_000", "Integers use at most 18 plain decimal digits: 1_000"),
        (b"module: " + b"9" * 5000, "Integers use at most 18 plain decimal digits: 9{40}$"),
        (b'module: "\\UFFFFFFFF"', "number out of range"),
        (b'module: "\\uD800"', "half of a surrogate pair"),
        (b"%YAML 1." + b"9" * 5000 + b"\n---\nmodule: {}\n", "number out of range"),
        (b"? [module]\n: value", "keys must be strings"),
        (b"module: first\nmodule: second", "Duplicate configuration key: module"),
        (b"module: &loop [*loop]", "aliases form a cycle"),
        (b"[" * 33 + b"x" + b"]" * 33, "nesting limit"),
        (b"[" + b"x," * 16_384 + b"x]", "expanded node or nesting limit"),
        (b" " * (256 * 1024 + 1), "byte limit"),
    ],
)
def test_rejects_unsafe_malformed_or_unbounded_yaml(tmp_path, content, message):
    path = tmp_path / "module.yaml"
    path.write_bytes(content)

    with pytest.raises(SemanticError, match=message) as raised:
        read_config_yaml(path)

    assert raised.value.code.startswith("CONFIG_")
    assert raised.value.span.source_name == path.as_posix()


def test_yaml_read_failure_preserves_the_file_location(tmp_path):
    missing = tmp_path / "missing.yaml"

    with pytest.raises(SemanticError, match="Cannot read") as raised:
        read_config_yaml(missing)

    assert raised.value.span.source_name == missing.as_posix()


def test_limits_exponential_alias_expansion(tmp_path):
    declarations = ["first: &node0 [input]"]
    declarations.extend(f"item{index}: &node{index} [*node{index - 1}, *node{index - 1}]" for index in range(1, 20))
    path = write_config(tmp_path / "module.yaml", "\n".join(declarations))

    with pytest.raises(SemanticError, match="expanded node or nesting limit"):
        read_config_yaml(path)


def test_reads_yaml_1_2_booleans_integers_and_null(tmp_path):
    path = write_config(tmp_path / "typed.yaml", 'flag: true\ndisabled: false\ncount: -7\nzero: 0\nmissing: null\nempty:\ntilde: ~\nquoted: "7"\n')

    assert read_config_yaml(path).value == {"flag": True, "disabled": False, "count": -7, "zero": 0, "missing": None, "empty": None, "tilde": None, "quoted": "7"}

    module = write_config(tmp_path / "module/module.yaml", "module: {name: true}\n")
    with pytest.raises(SemanticError, match="module.name must be a nonempty string"):
        analyze_source_config(module)


def test_compiler_limits_tighten_across_every_manifest_and_report_the_module_chain(tmp_path):
    project = write_config(tmp_path / "polyglue.yaml", "modules: [app/module.yaml]\ncompiler: {limits: {max_declarations: 50}}\n")
    app = write_config(tmp_path / "app/module.yaml", "module: {name: app}\ndependencies: {domain: {path: ../domain/module.yaml}}\ncompiler: {limits: {max_declarations: 40}}\n")
    write_config(tmp_path / "app/idl/app.idl", "import domain.User; record Account { owner: User; }")
    write_config(tmp_path / "domain/module.yaml", "module: {name: domain}\ncompiler:\n  limits:\n    max_text_input_bytes: 60\n")
    write_config(tmp_path / "domain/idl/domain.idl", "record User { id: uint64; name: string; email: string; active: bool; }")

    for config in (project, app):
        with pytest.raises(SemanticError, match=r"Source file exceeds the byte limit: .*domain.idl \(module chain: app -> domain\)") as raised:
            analyze_source_config(config)

        assert raised.value.code == "SOURCE_FILE_LIMIT"

    write_config(tmp_path / "domain/module.yaml", "module: {name: domain}\n")
    assert len(analyze_source_config(project).symbols) == 2
    write_config(tmp_path / "polyglue.yaml", "modules: [app/module.yaml]\ncompiler: {limits: {max_declarations: 1}}\n")

    with pytest.raises(SemanticError, match=r"Resolved declaration limit exceeded \(module chain: app -> domain\)"):
        analyze_source_config(project)


@pytest.mark.parametrize("value", ['"256"', "true", "0"])
def test_compiler_limits_accept_only_positive_integers(tmp_path, value):
    module = write_config(tmp_path / "module.yaml", f"module: {{name: app}}\ncompiler: {{limits: {{max_syntax_depth: {value}}}}}\n")

    with pytest.raises(SemanticError) as raised:
        analyze_source_config(module)

    assert raised.value.code.startswith("CONFIG_")


@pytest.mark.parametrize(("text", "message"), [("compiler: {limits: {max_depth: 3}}", "Unknown or unsupported compiler.limits keys: max_depth"), ("compiler: {cache: true}", "Unknown or unsupported compiler keys: cache"), ("compiler: []", "compiler must be a mapping")])
def test_rejects_unknown_compiler_settings(tmp_path, text, message):
    module = write_config(tmp_path / "module.yaml", f"module: {{name: app}}\n{text}\n")

    with pytest.raises(SemanticError, match=message):
        analyze_source_config(module)


def test_specialization_limits_report_the_expansion_chain(tmp_path):
    module = write_config(tmp_path / "module.yaml", "module: {name: app}\ncompiler: {limits: {max_specialization_depth: 2}}\n")
    write_config(tmp_path / "idl/app.idl", "record Box<T> { item: T; } specialize Box<int32> as One; specialize Box<One> as Two; specialize Box<Two> as Three;")

    with pytest.raises(SemanticError, match=r"Generic expansion exceeds the depth limit of 2: app.Box<app.Box<app.Box<int32>>> -> app.Box<app.Box<int32>> -> app.Box<int32>") as raised:
        analyze_source_config(module)

    assert raised.value.code == "SPECIALIZATION_LIMIT"
    write_config(tmp_path / "module.yaml", "module: {name: app}\ncompiler: {limits: {max_specializations: 2}}\n")

    with pytest.raises(SemanticError, match="Specialization count exceeds the limit of 2"):
        analyze_source_config(module)


@pytest.mark.parametrize(("module", "prefix"), [("polyglue", "polyglue"), ("polyglue.tools", "polyglue_tools"), ("polyglue_tools", "polyglue_tools")])
def test_c_prefixes_leave_the_support_library_namespace_alone(tmp_path, module, prefix):
    root = tmp_path / "module"
    root.mkdir()
    (root / "main.idl").write_text("record Item { id: int32; }", encoding="utf-8")
    (root / "module.yaml").write_text(f"module: {{name: {module}}}\nsources: [main.idl]\n", encoding="utf-8")

    remedy = "Set targets.c.prefix" if module == "polyglue_tools" else "Rename the module"

    with pytest.raises(SemanticError, match=f"Module {module} derives the C prefix {prefix}, which the PolyGlue support library reserves. {remedy}.") as raised:
        Compiler.from_file(root / "module.yaml").validate("c")

    assert raised.value.code == "NATIVE_NAME"

    (root / "module.yaml").write_text(f"module: {{name: {module}}}\nsources: [main.idl]\ntargets: {{c: {{prefix: {prefix}}}}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="Invalid targets.c.prefix"):
        Compiler.from_file(root / "module.yaml").validate("c")

    (root / "module.yaml").write_text(f"module: {{name: {module}}}\nsources: [main.idl]\ntargets: {{c: {{prefix: tools}}}}\n", encoding="utf-8")

    if module == "polyglue_tools":
        assert Compiler.from_file(root / "module.yaml").validate("c").records[0].type.c_name == "tools_item"
        return

    # The headers of these modules would go to the folder of the headers of the support library, which no prefix changes.
    with pytest.raises(SemanticError, match=f"Module {module} writes its headers to the folder polyglue, which holds other code. Rename the module.") as raised:
        Compiler.from_file(root / "module.yaml").validate("c")

    assert raised.value.code == "NATIVE_NAME"


def binary_of(config: Path) -> set[str]:
    _, manifests, _ = load_source_config(config)
    return {manifest.binary for manifest in manifests.values()}


def test_the_app_binary_is_named_once_and_shared_by_every_module(tmp_path):
    write_config(tmp_path / "domain/module.yaml", "module: {name: app.domain}\nsources: [main.idl]\n")
    write_config(tmp_path / "domain/main.idl", "record User {}")
    write_config(tmp_path / "repository/module.yaml", "module: {name: repository}\nsources: [main.idl]\ndependencies: {domain: {path: ../domain/module.yaml}}\n")
    write_config(tmp_path / "repository/main.idl", "import app.domain.User; record Account { owner: User; }")

    assert binary_of(write_config(tmp_path / "named.yaml", "project: {name: Shop App, binary: shop}\nmodules: [repository/module.yaml]\n")) == {"shop"}
    assert binary_of(write_config(tmp_path / "titled.yaml", "project: {name: Shop App}\nmodules: [repository/module.yaml]\n")) == {"shop_app"}
    assert binary_of(write_config(tmp_path / "untitled.yaml", "modules: [domain/module.yaml, repository/module.yaml]\n")) == {"app_domain"}
    assert binary_of(tmp_path / "repository/module.yaml") == {"repository"}

    with pytest.raises(SemanticError, match="Cannot derive an app binary name from '2026'. Set project.binary.") as raised:
        load_source_config(write_config(tmp_path / "numbered.yaml", "project: {name: '2026'}\nmodules: [domain/module.yaml]\n"))

    with pytest.raises(SemanticError, match="Cannot derive an app binary name from '_2026'. Set module.binary."):
        load_source_config(write_config(tmp_path / "numbered-module.yaml", "module: {name: _2026}\nsources: [domain/main.idl]\n"))

    assert raised.value.code == "CONFIG_VALUE"


@pytest.mark.parametrize(("config", "message"), [("project.yaml", "Name the app binary only in project.binary"), ("repository/module.yaml", "Name the app binary only in the module YAML that is generated")])
def test_only_the_generated_module_yaml_names_the_app_binary(tmp_path, config, message):
    write_config(tmp_path / "domain/module.yaml", "module: {name: domain, binary: domain_core}\nsources: [main.idl]\n")
    write_config(tmp_path / "domain/main.idl", "record User {}")
    write_config(tmp_path / "repository/module.yaml", "module: {name: repository, binary: shop}\nsources: [main.idl]\ndependencies: {domain: {path: ../domain/module.yaml}}\n")
    write_config(tmp_path / "repository/main.idl", "import domain.User; record Account { owner: User; }")
    write_config(tmp_path / "project.yaml", "modules: [repository/module.yaml]\n")

    with pytest.raises(SemanticError, match=message) as raised:
        load_source_config(tmp_path / config)

    assert raised.value.code == "CONFIG_VALUE"
    assert raised.value.span.source_name.endswith("module.yaml")
    assert binary_of(tmp_path / "domain/module.yaml") == {"domain_core"}


@pytest.mark.parametrize("outputs", [("shared", "shared/cpp"), ("shared/c", "shared"), ("generated/cpp/c", None)])
def test_nested_outputs_of_one_module_fail_before_anything_is_written(tmp_path, capsys, outputs):
    first, second = outputs
    module = write_config(tmp_path / "module.yaml", f"module: {{name: app}}\nsources: [app.idl]\ntargets:\n  c: {{output: {first}}}\n  cpp: {'{output: ' + second + '}' if second else '{}'}\n")
    write_config(tmp_path / "app.idl", "record User { id: int32; }")
    before = sorted(tmp_path.rglob("*"))

    for command in ("support", "validate", "generate"):
        assert main([command, "--config", str(module)]) == 1
        assert "module.yaml:5:" in (error := capsys.readouterr().err) and "OUTPUT_PATH: The cpp output of module app shares its folder with module app" in error

    assert sorted(tmp_path.rglob("*")) == before


@pytest.mark.parametrize("outputs", [("shared", "shared"), ("shared", "shared/cpp"), ("shared/c", "shared"), ("Shared", "shared"), ("generated/cpp/c", None)])
def test_outputs_two_modules_would_share_fail_before_anything_is_written(tmp_path, capsys, outputs):
    first, second = outputs
    write_config(tmp_path / "cart.yaml", f"module: {{name: cart}}\nsources: [cart.idl]\ntargets:\n  c: {{output: {first}}}\n")
    write_config(tmp_path / "stock.yaml", f"module: {{name: stock}}\nsources: [stock.idl]\ntargets:\n  cpp: {'{output: ' + second + '}' if second else '{}'}\n")
    write_config(tmp_path / "cart.idl", "record Cart { id: int32; }")
    write_config(tmp_path / "stock.idl", "record Stock { id: int32; }")
    project = write_config(tmp_path / "polyglue.yaml", "modules: [cart.yaml, stock.yaml]\n")
    before = sorted(tmp_path.rglob("*"))

    for command in ("support", "validate", "generate"):
        assert main([command, "--config", str(project)]) == 1
        assert "stock.yaml:4:" in (error := capsys.readouterr().err) and "OUTPUT_PATH: The cpp output of module stock shares its folder with module cart" in error

    assert sorted(tmp_path.rglob("*")) == before


def test_a_module_whose_output_another_module_uses_generates_alone_elsewhere(tmp_path, capsys):
    write_config(tmp_path / "module.yaml", "module: {name: outer}\ntargets: {c: {output: inner/generated}}\n")
    write_config(tmp_path / "inner/module.yaml", "module: {name: inner}\ntargets: {c: {}}\n")
    write_config(tmp_path / "idl/outer.idl", "record Outer { id: int32; }")
    project = write_config(tmp_path / "polyglue.yaml", "modules: [module.yaml, inner/module.yaml]\n")

    assert main(["generate", "--config", str(project)]) == 1
    assert "The c output of module outer shares its folder with module inner" in capsys.readouterr().err

    # The support folder is written for the project as it is configured, so the inner module moves first.
    write_config(tmp_path / "inner/module.yaml", "module: {name: inner}\ntargets: {c: {output: own}}\n")
    assert main(["support", "--config", str(project)]) == 0
    write_config(tmp_path / "inner/module.yaml", "module: {name: inner}\ntargets: {c: {}}\n")
    assert main(["generate", "--config", str(project), "--module", "outer", "--target", "c", "--output", str(tmp_path / "out")]) == 0


def test_an_empty_module_file_uses_every_default(tmp_path):
    config = write_config(tmp_path / "user-service/module.yaml", "# Every setting has a default.\n")
    write_config(config.parent / "idl/user.idl", "record User { id: int64; }")

    assert list(analyze_source_config(config).symbols) == [("user_service", "User")]


def test_symlink_loops_are_configuration_errors(tmp_path):
    (tmp_path / "loop").symlink_to(tmp_path / "loop")
    config = write_config(tmp_path / "module.yaml", "module: {name: app}\ndependencies: {shared: {path: loop/module.yaml}}\n")

    with pytest.raises(SemanticError, match="Cannot resolve the configuration file"):
        analyze_source_config(config)

    write_config(config, "module: {name: app}\nsources: [app.idl]\ntargets: {c: {templates: {directory: loop}}}\n")
    write_config(tmp_path / "app.idl", "record App { id: int32; }")

    with pytest.raises(SemanticError, match="targets.c.templates.directory does not exist"):
        analyze_source_config(config)

    write_config(config, "module: {name: app}\nsources: [app.idl]\n")

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("c", tmp_path / "loop/out")

    assert raised.value.code.startswith("OUTPUT_")


def test_an_output_folder_that_cannot_be_created_is_an_output_error(tmp_path, capsys):
    module = f"module: {{name: app}}\nsources: [app.idl]\ntargets: {{c: {{output: {'a' * 300}/c}}}}\n"
    write_config(tmp_path / "app/module.yaml", module)
    write_config(tmp_path / "app/app.idl", "record User { id: int32; }")
    project = write_config(tmp_path / "polyglue.yaml", f"project: {{support: {'a' * 300}/support}}\nmodules: [app/module.yaml]\n")

    assert main(["support", "--config", str(project)]) == 1
    assert "OUTPUT_WRITE: Could not create the output folder" in capsys.readouterr().err

    write_config(project, "project: {support: vendor/support}\nmodules: [app/module.yaml]\n")
    write_config(tmp_path / "vendor", "A file of the app.")
    assert main(["support", "--config", str(project)]) == 1
    assert "OUTPUT_PATH: Configured output path component is not a plain directory" in capsys.readouterr().err

    write_config(project, "modules: [app/module.yaml]\n")
    assert main(["support", "--config", str(project)]) == 0
    assert main(["generate", "--config", str(project)]) == 1
    assert "OUTPUT_WRITE: Could not write the output" in capsys.readouterr().err


def test_a_run_that_cannot_create_a_folder_leaves_the_project_as_it_was(tmp_path):
    for name, output in (("cart", "generated"), ("stock", "a" * 300)):
        write_config(tmp_path / name / "module.yaml", f"module: {{name: {name}}}\nsources: [{name}.idl]\ntargets: {{c: {{output: {output}}}}}\n")
        write_config(tmp_path / name / f"{name}.idl", "record User { id: int32; }")

    project = write_config(tmp_path / "polyglue.yaml", "modules: [cart/module.yaml, stock/module.yaml]\n")
    assert main(["support", "--config", str(project)]) == 0
    before = {path for path in tmp_path.rglob("*") if path.is_file()}

    assert main(["generate", "--config", str(project)]) == 1
    assert {path for path in tmp_path.rglob("*") if path.is_file()} == before


@pytest.mark.parametrize(("target", "setting", "name", "accepted"), [("java", "package", "app.native", "app.record"), ("dart", "package", "class", "async"), ("swift", "module", "Swift", "actor"), ("swift", "module", "protocol", "Protocols")])
def test_names_a_language_reserves_are_rejected_in_its_setting(tmp_path, target, setting, name, accepted):
    config = write_config(tmp_path / "module.yaml", f"module: {{name: app}}\ntargets: {{{target}: {{{setting}: {name}}}}}\n")

    with pytest.raises(SemanticError, match=f"Invalid targets.{target}.{setting}: {name}"):
        analyze_source_config(config)

    write_config(config, f"module: {{name: app}}\ntargets: {{{target}: {{{setting}: {accepted}}}}}\n")
    analyze_source_config(config)


@pytest.mark.parametrize(("target", "module", "name", "setting"), [("java", "app.native", "app.native", "package"), ("kotlin", "java.app", "java.app", "package"), ("dart", "final", "final", "package"), ("python", "lambda", "lambda", "package"), ("swift", "any", "Any", "module")])
def test_a_module_name_a_language_reserves_needs_a_setting(tmp_path, target, module, name, setting):
    config = write_config(tmp_path / "module.yaml", f"module: {{name: {module}}}\nsources: [app.idl]\n")
    write_config(tmp_path / "app.idl", "record User { id: int32; }")

    with pytest.raises(SemanticError, match=f"{name}, which the language reserves. Set targets.{target}.{setting}") as raised:
        Compiler.from_file(config).validate(target)

    assert raised.value.code == "NATIVE_NAME"
    write_config(config, f"module: {{name: {module}}}\nsources: [app.idl]\ntargets: {{{target}: {{{setting}: store}}}}\n")
    Compiler.from_file(config).validate(target)
