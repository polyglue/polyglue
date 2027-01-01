import re

import pytest

from polyglue.compiler import Compiler


# One app binary links the bridge of every language, and the linker keeps one of two classes with the same qualified name, so each class names its language.
@pytest.mark.parametrize("target", ["java", "kotlin"])
def test_the_bridge_of_each_language_has_its_own_namespace(tmp_path, target):
    config = tmp_path / "module.yaml"
    config.write_text(f"module:\n  name: shop\nsources: [shop.idl]\ntargets:\n  {target}: {{}}\n", encoding="utf-8")
    (tmp_path / "shop.idl").write_text("interface Cart { add(price: int32): int32; }\n", encoding="utf-8")
    bundle = tmp_path / target
    Compiler.from_file(config).generate(target, bundle)
    bridge = "\n".join(path.read_text(encoding="utf-8") for path in bundle.rglob("*.cpp"))

    assert re.findall(r"^template class (polyglue::jni::InterfaceBinding<.*>);$", bridge, re.MULTILINE) == [f"polyglue::jni::InterfaceBinding<shop::Cart, polyglue::jni::{target.capitalize()}>"]
