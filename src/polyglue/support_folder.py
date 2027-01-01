import json
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory

from polyglue.output_error import output_error
from polyglue.output_inventory import MANIFEST
from polyglue.output_lock import output_lock
from polyglue.project_manifest import MAX_MANIFEST_BYTES
from polyglue.real_path import real_path

# The mark of the support folder in its manifest.
SUPPORT = "support"


# The one folder of an app with the support library. The app keeps it in its repository and never edits it.
class SupportFolder:
    def __init__(self, root: Path, folder: Path) -> None:
        self.root = root
        self.folder = folder
        self.backup = folder.with_name(f".{folder.name}.polyglue-previous")

    # The manifest of a folder PolyGlue wrote. Any version replaces the folder of any other one, so only the mark counts.
    @staticmethod
    def manifest(folder: Path) -> dict[str, object] | None:
        path = folder / MANIFEST

        if path.is_symlink() or not path.is_file():
            return None

        with path.open("rb") as stream:
            raw = stream.read(MAX_MANIFEST_BYTES)

        try:
            data = json.loads(raw)
        except (ValueError, RecursionError):
            return None

        return data if isinstance(data, dict) and data.get("target") == SUPPORT else None

    # Replaces the folder as a whole, so an older copy leaves with everything in it, and only a folder that PolyGlue wrote is replaced.
    def replace(self, files: dict[str, bytes], metadata: dict[str, object]) -> None:
        manifest = {"target": SUPPORT, "files": {name: sha256(contents).hexdigest() for name, contents in files.items()}, **metadata}
        contents = files | {MANIFEST: (json.dumps(manifest, indent=2, sort_keys=True) + "\n").encode("utf-8")}

        if real_path(self.folder) != self.folder:
            raise output_error("OUTPUT_PATH", self.folder, "Use a support folder without symlink components")

        with output_lock(self.root):
            for folder in (self.folder, self.backup):
                if folder.exists() and SupportFolder.manifest(folder) is None:
                    raise output_error("OUTPUT_UNOWNED", folder, "This folder is not a PolyGlue support folder, so it was not replaced. Choose another folder in project.support, or delete this one")

            self.exchange(contents)

    # The new folder is complete before the old one leaves, and a failed exchange puts the old one back.
    def exchange(self, contents: dict[str, bytes]) -> None:
        with TemporaryDirectory(prefix=f".{self.folder.name}.polyglue-", dir=self.folder.parent) as staging:
            staged = Path(staging) / SUPPORT

            for name, data in contents.items():
                destination = staged / name
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.write_bytes(data)

            if self.folder.exists():
                # A backup beside a complete folder is what an interrupted run left behind.
                self.discard()
                self.folder.rename(self.backup)

            try:
                staged.rename(self.folder)
            except OSError:
                if self.backup.exists():
                    self.backup.rename(self.folder)

                raise

        self.discard()

    def discard(self) -> None:
        if self.backup.exists():
            with TemporaryDirectory(prefix=".polyglue-cleanup-", dir=self.folder.parent) as cleanup:
                self.backup.rename(Path(cleanup) / "previous")
