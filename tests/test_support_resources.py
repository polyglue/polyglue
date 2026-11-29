from base64 import urlsafe_b64encode
from hashlib import sha256
from importlib.metadata import FileHash, PackagePath
from types import SimpleNamespace

import pytest

from polyglue import support_resources
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

_CONTENTS = b"Valid native support resource"
_HASH = urlsafe_b64encode(sha256(_CONTENTS).digest()).decode("ascii").rstrip("=")


@pytest.mark.parametrize("fault", ["missing-inventory", "bad-hash", "missing-file", "symlink", "path-escape", "missing-hash", "bad-algorithm", "missing-size", "oversized", "length-changed"])
def test_rejects_incomplete_or_changed_installed_support(tmp_path, monkeypatch, fault):
    root = tmp_path / "installed"
    root.mkdir()
    native_support = root / "CMakeLists.txt"

    entry = PackagePath("installed/CMakeLists.txt")
    entry.hash = FileHash(f"sha256={_HASH}")
    entry.size = len(_CONTENTS)
    entries = [entry]

    if fault != "missing-file":
        native_support.write_bytes(_CONTENTS)

    if fault == "missing-inventory":
        entries = []
    elif fault == "symlink":
        native_support.unlink()
        target = tmp_path / "outside.txt"
        target.write_bytes(_CONTENTS)
        native_support.symlink_to(target)
    elif fault == "path-escape":
        entries.append(PackagePath("installed/../outside.txt"))
    elif fault == "bad-hash":
        native_support.write_bytes(b"X" * len(_CONTENTS))
    elif fault == "missing-hash":
        entry.hash = None
    elif fault == "bad-algorithm":
        entry.hash = FileHash(f"sha1={_HASH}")
    elif fault == "missing-size":
        entry.size = None
    elif fault == "oversized":
        entry.size = 17 * 1024 * 1024
    elif fault == "length-changed":
        native_support.write_bytes(b"Short")

    installed = SimpleNamespace(files=entries, locate_file=lambda path: tmp_path / path)
    monkeypatch.setattr(support_resources, "distribution", lambda _: installed)
    span = SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0)

    with pytest.raises(SemanticError) as raised:
        support_resources.load_native_support(span)

    assert raised.value.code == "SUPPORT_RESOURCES"
