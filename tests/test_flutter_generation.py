import json
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SHOP = "record Product { name: string; } interface Cart +cpp { static create(): Cart; add(product: Product): int32; }"


def module(root: Path, name: str, source: str, targets: str, dependencies: tuple[str, ...] = (), header: str = "") -> Path:
    (root / name).mkdir(parents=True)
    (root / name / f"{name}.idl").write_text(source, encoding="utf-8")
    needed = "".join(f"  {dependency}: {{path: ../{dependency}/module.yaml}}\n" for dependency in dependencies)
    section = f"dependencies:\n{needed}" if needed else ""
    config = root / name / "module.yaml"
    config.write_text(f"module: {{name: {name}{header}}}\nsources: [{name}.idl]\n{section}targets: {targets}\n", encoding="utf-8")
    return config


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def generate(config: Path) -> None:
    compiler = Compiler.from_file(config)

    for name in compiler.modules():
        for target in compiler.declared_targets(name):
            compiler.validate(target, name)
            compiler.generate(target, compiler.prepare_output(target, name), module=name)


def test_a_flutter_plugin_exports_the_dart_package_and_bundles_the_app_binary(tmp_path):
    config = module(tmp_path, "shop", SHOP, "{dart: {package: app_shop}, flutter: {}}", header=", version: 1.2.3, binary: shop_app")

    generate(config)

    output = tmp_path / "shop/generated/flutter"
    manifest = json.loads(read(output / "polyglue-manifest.json"))
    assert sorted(manifest["files"]) == ["flutter-support/hook/build.dart", "flutter-support/linux/CMakeLists.txt", "flutter-support/pubspec.yaml", "flutter/lib/app_shop_flutter.dart", "flutter/pubspec.yaml"]
    assert len(manifest["abi"]) == 64
    assert read(output / "flutter/lib/app_shop_flutter.dart").endswith("export 'package:app_shop/app_shop.dart';\n")
    pubspec = read(output / "flutter/pubspec.yaml")
    assert "name: app_shop_flutter\npublish_to: none\nversion: 1.2.3\n" in pubspec
    assert pubspec.endswith("  polyglue_flutter:\n    path: ../flutter-support\n  app_shop:\n    path: ../../dart/dart\n")
    hook = read(output / "flutter-support/hook/build.dart")
    assert "'android/$architecture/libshop_app.so'" in hook and "'windows/$architecture/shop_app.dll'" in hook


def test_every_flutter_plugin_of_an_app_uses_one_support_plugin(tmp_path):
    module(tmp_path, "base", "record Money { cents: int32; }", "{dart: {include_prefix: app/base}, flutter: {}}")
    module(tmp_path, "models", "import base.Money; record Price { money: Money; }", "{dart: {include_prefix: app/models}}", ("base",))
    module(tmp_path, "shop", "import models.Price; record Item { price: Price; }", "{dart: {}, flutter: {package: shop_plugin}}", ("models",))
    module(tmp_path, "audio", "record Track { name: string; }", "{dart: {}, flutter: {}}")
    (tmp_path / "polyglue.yaml").write_text("project: {name: app}\nmodules: [base/module.yaml, models/module.yaml, shop/module.yaml, audio/module.yaml]\n", encoding="utf-8")

    generate(tmp_path / "polyglue.yaml")

    assert (tmp_path / "audio/generated/flutter/flutter-support/hook/build.dart").is_file()
    assert not (tmp_path / "base/generated/flutter/flutter-support").exists()
    assert "path: ../../../../audio/generated/flutter/flutter-support\n" in read(tmp_path / "shop/generated/flutter/flutter/pubspec.yaml")

    # A module generated on its own uses the support plugin of the module it reaches through another one without a plugin.
    output = tmp_path / "out"
    Compiler.from_file(tmp_path / "shop/module.yaml").generate("flutter", output)
    pubspec = read(output / "flutter/pubspec.yaml")
    assert "path: ../../base/generated/flutter/flutter-support\n" in pubspec and "path: ../../shop/generated/dart/dart\n" in pubspec
    assert not (output / "flutter-support").exists()


def test_flutter_dependencies_must_share_one_support_plugin(tmp_path):
    module(tmp_path, "base", "record Money { cents: int32; }", "{dart: {include_prefix: app/base}, flutter: {}}")
    module(tmp_path, "audio", "import base.Money; record Track { price: Money; }", "{dart: {include_prefix: app/audio}, flutter: {}}", ("base",))
    module(tmp_path, "tools", "record Tool { name: string; }", "{flutter: {}, dart: {include_prefix: app/tools}}")
    config = module(tmp_path, "shop", "import base.Money; record Item { price: Money; }", "{dart: {}, flutter: {}}", ("base", "audio", "tools"))

    with pytest.raises(SemanticError, match="different support plugins") as raised:
        Compiler.from_file(config).validate("flutter")

    assert raised.value.code == "FLUTTER_SUPPORT"


@pytest.mark.parametrize(
    ("targets", "code", "message"),
    [
        ("{flutter: {}}", "CONFIG_VALUE", "targets.flutter needs targets.dart"),
        ("{dart: {}}", "TARGET_UNSUPPORTED", "Declare targets.flutter and targets.dart"),
        ("{dart: {}, flutter: {package: shop}}", "CONFIG_VALUE", "must differ from the Dart package"),
        ("{dart: {}, flutter: {package: polyglue_flutter}}", "CONFIG_VALUE", "must differ from the Dart package"),
        ("{dart: {}, flutter: {package: Shop-App}}", "CONFIG_VALUE", "targets.flutter.package"),
    ],
)
def test_flutter_settings_that_cannot_form_a_plugin_are_rejected(tmp_path, targets, code, message):
    config = module(tmp_path, "shop", SHOP, targets)

    with pytest.raises(SemanticError, match=message) as raised:
        Compiler.from_file(config).validate("flutter")

    assert raised.value.code == code


def test_the_support_plugin_compiles_the_jvm_sources_of_every_module_on_android(tmp_path):
    module(tmp_path, "base", "record Money { cents: int32; }", "{dart: {include_prefix: app/base}, java: {package: app.base, include_prefix: app/base}}")
    module(tmp_path, "shop", "import base.Money; record Item { price: Money; }", "{dart: {}, java: {package: app.shop}, kotlin: {min_sdk: 24, include_prefix: app/shop}, flutter: {}}", ("base",))
    module(tmp_path, "audio", "record Track { name: string; }", "{dart: {}, kotlin: {}, flutter: {}}")
    (tmp_path / "polyglue.yaml").write_text("project: {name: app}\nmodules: [base/module.yaml, shop/module.yaml, audio/module.yaml]\n", encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "polyglue.yaml")
    compiler.generate("flutter", compiler.prepare_output("flutter", ("audio",)), module=("audio",))
    compiler.generate("flutter", compiler.prepare_output("flutter", ("shop",)), module=("shop",))

    # The Kotlin support is internal to one Gradle module, so one library compiles it with the sources of every module.
    support = tmp_path / "audio/generated/flutter/flutter-support"
    build = read(support / "android/build.gradle.kts")
    folders = [line.split('"')[1] for line in build.splitlines() if "java.srcDirs" in line]
    base, shop, audio = "../../../../../base/generated", "../../../../../shop/generated", "../../.."
    assert folders == ["src/main/kotlin", f"{base}/java/support/java", f"{base}/java/support/jvm", f"{audio}/kotlin/support/kotlin", f"{base}/java/java", f"{shop}/java/java", f"{audio}/kotlin/kotlin", f"{shop}/kotlin/kotlin"]
    assert "minSdk = 26" in build
    assert "PolyGlueBinary.load()" in read(support / "android/src/main/kotlin/polyglue/support/flutter/PolyGluePlugin.kt")
    assert "        pluginClass: PolyGluePlugin\n      linux:\n        ffiPlugin: true\n" in read(support / "pubspec.yaml")
    assert not (tmp_path / "shop/generated/flutter/flutter-support").exists()


def test_a_module_with_jvm_sources_needs_the_project_of_its_support_plugin(tmp_path):
    module(tmp_path, "base", "record Money { cents: int32; }", "{dart: {include_prefix: app/base}, flutter: {}}")
    config = module(tmp_path, "shop", "import base.Money; record Item { price: Money; }", "{dart: {}, kotlin: {}, flutter: {}}", ("base",))

    with pytest.raises(SemanticError, match="does not compile the Java and Kotlin sources of shop") as raised:
        Compiler.from_file(config).validate("flutter")

    assert raised.value.code == "FLUTTER_SUPPORT"
