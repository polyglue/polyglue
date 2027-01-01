import json
import re
from hashlib import file_digest
from os.path import normpath, relpath
from pathlib import Path

from polyglue.compiler_limits import DEFAULT_LIMITS
from polyglue.output_error import output_error
from polyglue.output_inventory import MANIFEST, OutputInventory

FORMAT = 2
# An entry is a path and a digest, about 128 bytes, so every declaration the limits allow has room for 32 files in every language.
MAX_MANIFEST_BYTES = DEFAULT_LIMITS.max_declarations * 32 * 128 * 10
SHA256 = re.compile(r"[a-f0-9]{64}")

type BundleRecord = dict[str, object]


# The list of the files PolyGlue wrote for a project, in one file beside its YAML. A file it does not list belongs to somebody else.
class ProjectManifest:
    def __init__(self, root: Path) -> None:
        self.root = root
        self.path = root / MANIFEST
        self.bundles: dict[tuple[str, str], BundleRecord] = {}
        # The hashes of the files a run was writing when it stopped, by their path from the root.
        self.pending: dict[str, str] = {}

        if self.path.is_symlink() or (self.path.exists() and not self.path.is_file()):
            raise output_error("OUTPUT_PATH", self.path, "The manifest must be a regular file")

        if self.path.exists():
            self.read()

    def read(self) -> None:
        with self.path.open("rb") as stream:
            raw = stream.read(MAX_MANIFEST_BYTES + 1)

        try:
            data = json.loads(raw) if len(raw) <= MAX_MANIFEST_BYTES else None
        except (ValueError, RecursionError):
            data = None

        if not isinstance(data, dict) or data.get("format") != FORMAT or not isinstance(data.get("bundles"), dict) or not ProjectManifest.hashes(data.get("pending", {})):
            raise output_error("OUTPUT_UNOWNED", self.path, "This manifest is damaged or belongs to another version of PolyGlue. Restore it, or delete it together with the generated folders, and generate again")

        for module, targets in data["bundles"].items():
            for target, record in targets.items() if isinstance(targets, dict) else ():
                if not isinstance(record, dict) or not isinstance(record.get("output"), str) or not ProjectManifest.hashes(record.get("files")) or OutputInventory.problem(record["files"]) is not None:
                    raise output_error("OUTPUT_UNOWNED", self.path, f"The manifest has an invalid entry for {module} in {target}. Restore it, or delete it together with the generated folders, and generate again")

                self.bundles[module, target] = record

        self.pending = data.get("pending", {})

    @staticmethod
    def hashes(files: object) -> bool:
        return isinstance(files, dict) and all(isinstance(digest, str) and SHA256.fullmatch(digest) is not None for digest in files.values())

    def place(self, path: Path) -> str:
        return Path(relpath(path, self.root)).as_posix()

    # The path of a recorded place, without its parent steps, so a symlink on the way stays visible.
    def locate(self, place: str) -> Path:
        return Path(normpath(self.root.joinpath(*place.split("/"))))

    def folder(self, record: BundleRecord) -> Path:
        return self.locate(str(record["output"]))

    # Every hash PolyGlue recorded for a file. The C headers of a module belong to several targets, and a file system that ignores case can report a file under an older spelling.
    def owned(self) -> dict[str, set[str]]:
        known: dict[str, set[str]] = {}

        for record in self.bundles.values():
            for name, digest in record["files"].items():
                known.setdefault(self.place(self.folder(record) / name).casefold(), set()).add(digest)

        for name, digest in self.pending.items():
            known.setdefault(name.casefold(), set()).add(digest)

        return known

    # The record of a bundle whose every file is still what PolyGlue wrote.
    def intact(self, module: tuple[str, ...], target: str, folder: Path) -> BundleRecord | None:
        record = self.bundles.get((".".join(module), target))

        if record is None or self.pending or record["output"] != self.place(folder):
            return None

        return record if all(ProjectManifest.digest(folder / name) == digest for name, digest in record["files"].items()) else None

    @staticmethod
    def digest(path: Path) -> str | None:
        if path.is_symlink() or not path.is_file():
            return None

        with path.open("rb") as stream:
            return file_digest(stream, "sha256").hexdigest()

    def document(self) -> bytes:
        bundles: dict[str, dict[str, BundleRecord]] = {}

        for (module, target), record in sorted(self.bundles.items()):
            bundles.setdefault(module, {})[target] = record

        data = {"format": FORMAT, "bundles": bundles} | ({"pending": self.pending} if self.pending else {})
        return (json.dumps(data, indent=2, sort_keys=True) + "\n").encode("utf-8")
