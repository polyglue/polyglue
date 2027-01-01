from base64 import urlsafe_b64encode
from hashlib import sha256
from importlib.metadata import FileHash, PackagePath
from types import SimpleNamespace

import pytest

from polyglue import support_resources
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

CONTENTS = b"Valid native support resource"
HASH = urlsafe_b64encode(sha256(CONTENTS).digest()).decode("ascii").rstrip("=")


@pytest.mark.parametrize("fault", ["missing-inventory", "bad-hash", "missing-file", "symlink", "path-escape", "missing-hash", "bad-algorithm", "missing-size", "oversized", "length-changed"])
def test_rejects_incomplete_or_changed_installed_support(tmp_path, monkeypatch, fault):
    root = tmp_path / "installed"
    (root / "cmake").mkdir(parents=True)
    native_support = root / "cmake/polyglue.cmake"

    entry = PackagePath("installed/cmake/polyglue.cmake")
    entry.hash = FileHash(f"sha256={HASH}")
    entry.size = len(CONTENTS)
    entries = [entry]

    if fault != "missing-file":
        native_support.write_bytes(CONTENTS)

    if fault == "missing-inventory":
        entries = []
    elif fault == "symlink":
        native_support.unlink()
        target = tmp_path / "outside.txt"
        target.write_bytes(CONTENTS)
        native_support.symlink_to(target)
    elif fault == "path-escape":
        entries.append(PackagePath("installed/../outside.txt"))
    elif fault == "bad-hash":
        native_support.write_bytes(b"X" * len(CONTENTS))
    elif fault == "missing-hash":
        entry.hash = None
    elif fault == "bad-algorithm":
        entry.hash = FileHash(f"sha1={HASH}")
    elif fault == "missing-size":
        entry.size = None
    elif fault == "oversized":
        entry.size = 17 * 1024 * 1024
    elif fault == "length-changed":
        native_support.write_bytes(b"Short")

    installed = SimpleNamespace(files=entries, locate_file=lambda path: tmp_path / path, read_text=lambda _: None)
    monkeypatch.setattr(support_resources, "distribution", lambda _: installed)
    span = SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0)

    with pytest.raises(SemanticError) as raised:
        support_resources.load_shared_support(span, frozenset({"c"}))

    assert raised.value.code == "SUPPORT_RESOURCES"


def test_a_regular_install_reads_its_verified_copy_for_the_target(tmp_path, monkeypatch):
    entries = [PackagePath("bin/polyglue"), PackagePath("installed/cmake/polyglue.cmake"), PackagePath("installed/swift/Provider.swift")]
    (tmp_path / "installed/swift").mkdir(parents=True)
    (tmp_path / "installed/cmake").mkdir()

    for entry in entries[1:]:
        (tmp_path / entry).write_bytes(CONTENTS)
        entry.hash = FileHash(f"sha256={HASH}")
        entry.size = len(CONTENTS)

    # pip records the bytecode it compiled with neither a size nor a hash.
    bytecode = PackagePath("installed/python/runtime/__pycache__/api.cpython-315.pyc")
    bytecode.size = None
    bytecode.hash = None
    entries.append(bytecode)

    installed = SimpleNamespace(files=entries, locate_file=lambda path: tmp_path / path, read_text=lambda _: None)
    monkeypatch.setattr(support_resources, "distribution", lambda _: installed)
    monkeypatch.setattr(support_resources, "CHECKOUT_SUPPORT", tmp_path / "missing")
    span = SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0)

    assert support_resources.load_shared_support(span, frozenset({"c"})) == {"cmake/polyglue.cmake": CONTENTS}
    assert support_resources.load_shared_support(span, frozenset({"swift"})) == {"cmake/polyglue.cmake": CONTENTS, "swift/Provider.swift": CONTENTS}


def editable(monkeypatch, root):
    package = SimpleNamespace(files=(), read_text=lambda _: '{"url": "file:///checkout", "dir_info": {"editable": true}}')
    monkeypatch.setattr(support_resources, "distribution", lambda _: package)
    monkeypatch.setattr(support_resources, "CHECKOUT_SUPPORT", root)


def test_an_editable_install_reads_the_support_of_its_checkout(tmp_path, monkeypatch):
    bytecode = tmp_path / "python/runtime/polyglue_support/__pycache__"
    bytecode.mkdir(parents=True)
    (bytecode / "words.pyc").write_bytes(b"bytecode")
    (bytecode.parent / "words.py").write_bytes(b"words")
    # Dart writes its own files into a package that somebody opened in the checkout.
    (tmp_path / "python/.dart_tool").mkdir()
    (tmp_path / "python/.dart_tool/package_config.json").write_bytes(b"{}")
    (tmp_path / "python/pubspec.lock").write_bytes(b"packages: {}")
    (tmp_path / "cmake").mkdir()
    (tmp_path / "cmake/polyglue.cmake").write_bytes(CONTENTS)
    editable(monkeypatch, tmp_path)
    span = SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0)

    assert support_resources.load_shared_support(span, frozenset({"python"})) == {"cmake/polyglue.cmake": CONTENTS, "python/polyglue_support/words.py": b"words"}

    (tmp_path / "cmake/polyglue.cmake").write_bytes(b"Edited after the install")

    assert support_resources.load_shared_support(span, frozenset({"c"})) == {"cmake/polyglue.cmake": b"Edited after the install"}


@pytest.mark.parametrize("fault", ["missing-root", "symlink", "oversized"])
def test_rejects_a_checkout_without_usable_support(tmp_path, monkeypatch, fault):
    root = tmp_path / "support"
    (root / "cmake").mkdir(parents=True)

    if fault != "missing-root":
        (root / "cmake/polyglue.cmake").write_bytes(CONTENTS)

    if fault == "symlink":
        (tmp_path / "outside.txt").write_bytes(CONTENTS)
        (root / "linked.txt").symlink_to(tmp_path / "outside.txt")
    elif fault == "oversized":
        monkeypatch.setattr(support_resources, "MAX_RESOURCE_BYTES", len(CONTENTS) - 1)

    editable(monkeypatch, root)

    with pytest.raises(SemanticError) as raised:
        support_resources.load_shared_support(SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0), frozenset({"c"}))

    assert raised.value.code == "SUPPORT_RESOURCES"
