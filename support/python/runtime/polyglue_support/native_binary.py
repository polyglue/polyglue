import sys
import threading
from collections.abc import Mapping
from importlib.machinery import EXTENSION_SUFFIXES, BuiltinImporter, ExtensionFileLoader, FileFinder, ModuleSpec
from importlib.util import module_from_spec
from types import ModuleType
from typing import ClassVar

from polyglue_support import binary
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# Opens the app binary on the first call that needs it. A missing binary fails that call and every later one, because a failed extension import does not succeed later in the same process.
class NativeBinary:
    lock: ClassVar[threading.Lock] = threading.Lock()
    opened: ClassVar[ModuleType | None] = None
    failure: ClassVar[str | None] = None

    # The native functions of one generated module, whose contract must come from the same version of the IDL.
    @classmethod
    def functions(cls, name: str, contract: str) -> Mapping[str, object]:
        linked = cls.open().modules.get(name)

        if linked is None:
            raise PolyGlueError(PolyGlueStatus.INCOMPATIBLE_CONTRACT, f"Module {name} is not linked into the app binary {binary.NAME}")

        found, functions = linked

        if found != contract:
            raise PolyGlueError(PolyGlueStatus.INCOMPATIBLE_CONTRACT, f"The app binary {binary.NAME} links module {name} from another version of the IDL")

        return functions

    @classmethod
    def open(cls) -> ModuleType:
        if cls.opened is not None:
            return cls.opened

        with cls.lock:
            if cls.opened is None and cls.failure is None:
                try:
                    cls.opened = cls.load(cls.find(binary.NAME))
                except ImportError as error:
                    cls.failure = f"PolyGlue could not import the app binary {binary.NAME}: {error}"

        if cls.opened is None:
            raise PolyGlueError(PolyGlueStatus.MISSING_BINARY, cls.failure)

        return cls.opened

    # A generated package can have the name of the app binary, and Python would import the package. So only extension files count here. A host program that links the binary in registers it inside this package, as polyglue_support.<binary>, because a built-in module hides every package of its name.
    @staticmethod
    def find(name: str) -> ModuleSpec:
        for folder in sys.path:
            spec = FileFinder(folder, (ExtensionFileLoader, EXTENSION_SUFFIXES)).find_spec(name)

            # A folder with the name alone gives a specification without a loader.
            if spec is not None and spec.loader is not None:
                return spec

        linked = BuiltinImporter.find_spec(f"polyglue_support.{name}")

        if linked is not None:
            return linked

        raise ImportError(f"No extension module named {name!r} is in the folders of sys.path", name=name)

    # The binary stays out of sys.modules, where its name can belong to the package.
    @staticmethod
    def load(spec: ModuleSpec) -> ModuleType:
        module = module_from_spec(spec)
        assert spec.loader is not None
        spec.loader.exec_module(module)
        return module
