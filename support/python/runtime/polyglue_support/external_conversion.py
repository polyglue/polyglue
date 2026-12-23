from collections.abc import Callable

from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# Runs the app adapters that convert external types.
class ExternalConversion:
    # A PolyGlueError passes through, and any other failure of the adapter becomes a PolyGlueError with the CONVERSION_FAILED status that keeps its message.
    @staticmethod
    def run[Source, Target](convert: Callable[[Source], Target], value: Source) -> Target:
        try:
            return convert(value)
        except PolyGlueError:
            raise
        except Exception as error:
            raise PolyGlueError(PolyGlueStatus.CONVERSION_FAILED, PolyGlueError.describe(error)[1]) from error
