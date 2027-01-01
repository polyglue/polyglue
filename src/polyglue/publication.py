from hashlib import sha256
from os import replace
from os.path import lexists
from pathlib import Path
from tempfile import NamedTemporaryFile

from polyglue.generated_bundle import GeneratedBundle
from polyglue.output_error import output_error
from polyglue.output_inventory import OutputInventory
from polyglue.output_lock import output_lock
from polyglue.project_manifest import ProjectManifest
from polyglue.real_path import real_path


# Writes the bundles of one run and the manifest of the project. Every file is checked before the first one changes, and a failed write puts back the files that already changed.
class Publication:
    def __init__(self, manifest: ProjectManifest, bundles: tuple[GeneratedBundle, ...], *, folders: tuple[Path, ...], complete: bool, overwrite_owned: bool) -> None:
        self.manifest = manifest
        self.bundles = bundles
        self.folders = folders
        self.complete = complete
        self.overwrite_owned = overwrite_owned
        self.owned = manifest.owned()
        self.writes: dict[Path, bytes] = {}
        self.removals: dict[Path, Path] = {}

    @staticmethod
    def publish(root: Path, bundles: tuple[GeneratedBundle, ...], *, folders: tuple[Path, ...] = (), complete: bool = False, overwrite_owned: bool = False) -> None:
        folder = root.absolute()
        Publication.check_names(bundles)

        try:
            folder.mkdir(exist_ok=True)
        except OSError as error:
            raise output_error("OUTPUT_WRITE", folder, f"Could not create the output folder: {error}") from error

        with output_lock(folder):
            Publication(ProjectManifest(folder), bundles, folders=folders, complete=complete, overwrite_owned=overwrite_owned).run()

    # A path that no system can hold, or that leads outside the folder, fails before anything exists on disk.
    @staticmethod
    def check_names(bundles: tuple[GeneratedBundle, ...]) -> None:
        for bundle in bundles:
            problem = OutputInventory.problem(bundle.files or ())

            if problem is not None:
                raise output_error("OUTPUT_INVENTORY", bundle.folder, problem)

    def run(self) -> None:
        records = self.records()
        self.check_modules(records)
        written = {bundle.folder / name: contents for bundle in self.bundles for name, contents in (bundle.files or {}).items()}

        for bundle in self.bundles:
            for name, contents in (bundle.files or {}).items():
                self.plan_write(bundle.folder, name, contents)

        kept = {self.manifest.folder(record) / name for record in records.values() for name in record["files"]} | written.keys()
        self.plan_removals(records, {self.manifest.place(path) for path in kept})
        self.plan_renames(written)
        self.commit(records, written)

    # The records after this run. A complete run also drops the modules and targets that the configuration no longer has.
    def records(self) -> dict[tuple[str, str], dict[str, object]]:
        records = {} if self.complete else dict(self.manifest.bundles)

        for bundle in self.bundles:
            key = (".".join(bundle.module), bundle.target)

            if bundle.files is None:
                if key not in self.manifest.bundles:
                    raise output_error("OUTPUT_BUSY", bundle.folder, "Another run changed the generated code at the same time. Generate again")

                records[key] = self.manifest.bundles[key]
                continue

            records[key] = {"output": self.manifest.place(bundle.folder), "files": {name: sha256(contents).hexdigest() for name, contents in bundle.files.items()}, **bundle.metadata}

        return records

    # Modules that share a folder would replace the files that have one name in both, such as the module map of Objective-C.
    def check_modules(self, records: dict[tuple[str, str], dict[str, object]]) -> None:
        owners: dict[str, tuple[str, str]] = {}

        for (module, _), record in records.items():
            for name, digest in record["files"].items():
                path = self.manifest.folder(record) / name
                owner, known = owners.setdefault(self.key(path), (module, digest))

                if owner != module and known != digest:
                    raise output_error("OUTPUT_PATH", path, f"The modules {owner} and {module} write different contents to this file. Give each module an output folder of its own")

    def key(self, path: Path) -> str:
        return self.manifest.place(path).casefold()

    def plan_write(self, folder: Path, name: str, contents: bytes) -> None:
        path = folder / name
        planned = self.writes.get(path)

        if planned is not None and planned != contents:
            raise output_error("OUTPUT_PATH", path, "Two targets write different contents to this file. Give each target an output folder of its own")

        self.check_folders(folder, path)

        if path.is_symlink() or (path.exists() and not path.is_file()):
            raise output_error("OUTPUT_PATH", path, "A generated file must be a regular file")

        digest = ProjectManifest.digest(path)

        if digest == sha256(contents).hexdigest():
            return

        known = self.owned.get(self.key(path))

        if digest is not None and known is None:
            raise output_error("OUTPUT_UNOWNED", path, "PolyGlue did not write this file, so it was not replaced. Move it to another folder and generate again")

        if digest is not None and digest not in known and not self.overwrite_owned:
            raise output_error("OUTPUT_MODIFIED", path, "Owned file was edited. Use --overwrite-owned to replace it")

        self.writes[path] = contents

    # A symlink below the output folder could lead a file elsewhere.
    def check_folders(self, folder: Path, path: Path) -> None:
        if real_path(folder) != folder:
            raise output_error("OUTPUT_PATH", folder, "Use an output folder without symlink components")

        for name in path.relative_to(folder).parents:
            parent = folder / name

            if parent.is_symlink() or (parent.exists() and not parent.is_dir()):
                raise output_error("OUTPUT_PATH", parent, "Output directories must be real directories")

    # A build compiles whole folders, so a file the IDL no longer produces leaves with the change that retired it. An edited one stops the run, because it holds work of the app.
    def plan_removals(self, records: dict[tuple[str, str], dict[str, object]], kept: set[str]) -> None:
        for key, record in self.manifest.bundles.items():
            folder = self.manifest.folder(record)

            if records.get(key) is not record:
                for name in record["files"]:
                    self.plan_removal(folder / name, folder, kept)

        # A run that stopped in the middle can leave files that no record has.
        for name in self.manifest.pending if self.complete else ():
            path = self.manifest.locate(name)
            self.plan_removal(path, path.parent, kept)

    def plan_removal(self, path: Path, folder: Path, kept: set[str]) -> None:
        current = ProjectManifest.digest(path)

        if self.manifest.place(path) in kept or current is None:
            return

        if not self.reachable(folder):
            raise output_error("OUTPUT_RETIRED", path, "The configuration no longer produces this file, and it is outside the project, so PolyGlue does not delete it. Move or delete it and generate again")

        if current not in self.owned[self.key(path)] and not self.overwrite_owned:
            raise output_error("OUTPUT_RETIRED", path, "The IDL no longer produces this file, and it was edited. Move your changes to a file of your own and delete it, or use --overwrite-owned")

        self.removals[path] = folder

    # A name that only changes its case is one file on macOS and Windows, where removing the old spelling also removes the new one, so the new one is written again.
    def plan_renames(self, written: dict[Path, bytes]) -> None:
        removed = {self.key(path) for path in self.removals}
        self.writes |= {path: contents for path, contents in written.items() if self.key(path) in removed}

    # The manifest is a file anybody can edit, so it only leads to files below the project, below a module it lists or below the folder of a bundle of this run.
    def reachable(self, folder: Path) -> bool:
        return real_path(folder) == folder and any(folder.is_relative_to(parent) for parent in (self.manifest.root, *self.folders, *(bundle.folder for bundle in self.bundles)))

    def commit(self, records: dict[tuple[str, str], dict[str, object]], written: dict[Path, bytes]) -> None:
        previous = self.manifest.path.read_bytes() if self.manifest.path.exists() else None

        if not self.writes and not self.removals and records == self.manifest.bundles and not self.manifest.pending:
            return

        # The manifest names the new contents before the first file changes, so a run that dies in the middle leaves no file PolyGlue does not know.
        self.manifest.pending |= {self.manifest.place(path): sha256(contents).hexdigest() for path, contents in self.writes.items()}
        saved = {path: path.read_bytes() if path.is_file() else None for path in (*self.removals, *self.writes)}

        try:
            self.write(self.manifest.path, self.manifest.document())

            for path in self.removals:
                path.unlink()

            # An emptied folder leaves before the new files come, so a name that only changes its case also changes on macOS and Windows.
            for path, folder in self.removals.items():
                self.prune(path.parent, folder)

            for path, contents in self.writes.items():
                path.parent.mkdir(parents=True, exist_ok=True)
                self.write(path, contents)

            self.manifest.bundles = records
            self.manifest.pending = self.unfinished(written)
            self.write(self.manifest.path, self.manifest.document())
        except OSError:
            self.restore(saved, previous)
            raise

    # The files an earlier run left half done and this run did not write, which the next run of their module needs to know.
    def unfinished(self, written: dict[Path, bytes]) -> dict[str, str]:
        done = {self.key(path) for path in written}
        return {name: digest for name, digest in self.manifest.pending.items() if name.casefold() not in done and ProjectManifest.digest(self.manifest.locate(name)) == digest}

    @staticmethod
    def write(path: Path, contents: bytes) -> None:
        with NamedTemporaryFile(dir=path.parent, prefix=".polyglue-", delete=False) as stream:
            staged = Path(stream.name)

        try:
            staged.write_bytes(contents)
            staged.chmod(0o644)
            replace(staged, path)
        except OSError:
            staged.unlink(missing_ok=True)
            raise

    # Puts back every file it can. The old manifest returns only when every file did, because the pending one still names what was written.
    def restore(self, saved: dict[Path, bytes | None], previous: bytes | None) -> None:
        kept = [path for path, contents in saved.items() if not Publication.put_back(path, contents)]

        if not kept:
            Publication.put_back(self.manifest.path, previous)

    @staticmethod
    def put_back(path: Path, contents: bytes | None) -> bool:
        try:
            if contents is not None:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(contents)
            elif lexists(path):
                path.unlink()
        except OSError:
            return False

        return True

    # A folder that lost its last file leaves with it.
    @staticmethod
    def prune(parent: Path, folder: Path) -> None:
        while parent.is_relative_to(folder) and parent.is_dir() and not any(parent.iterdir()):
            parent.rmdir()
            parent = parent.parent
