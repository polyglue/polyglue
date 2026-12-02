import importlib
import threading
from types import ModuleType
from typing import ClassVar

from polyglue_support import binary
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# Imports the app binary on the first call that needs it and checks once that it links the glue of each module from the same generation. A missing binary fails that call and every later one, because a failed extension import does not succeed later in the same process.
class NativeBinary:
    lock: ClassVar[threading.Lock] = threading.Lock()
    opened: ClassVar[ModuleType | None] = None
    failure: ClassVar[str | None] = None
    modules: ClassVar[dict[str, ModuleType]] = {}

    @classmethod
    def module(cls, name: str, contract: tuple[int, ...]) -> ModuleType:
        glue = cls.modules.get(name)

        if glue is not None:
            return glue

        with cls.lock:
            found = getattr(cls.open(), name, None)

            if not isinstance(found, ModuleType):
                raise PolyGlueError(PolyGlueStatus.INCOMPATIBLE_CONTRACT, f"Module {name} is not linked into the app binary {binary.NAME}")

            if tuple(found.contract()) != contract:
                raise PolyGlueError(PolyGlueStatus.INCOMPATIBLE_CONTRACT, f"The app binary {binary.NAME} links module {name} from another generation")

            cls.modules[name] = found
            return found

    @classmethod
    def open(cls) -> ModuleType:
        if cls.opened is None and cls.failure is None:
            try:
                cls.opened = importlib.import_module(binary.NAME)
            except ImportError as error:
                cls.failure = f"PolyGlue could not import the app binary {binary.NAME}: {error}"

        if cls.opened is None:
            raise PolyGlueError(PolyGlueStatus.MISSING_BINARY, cls.failure)

        return cls.opened
