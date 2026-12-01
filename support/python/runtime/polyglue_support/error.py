from polyglue_support.status import PolyGlueStatus


# A failure of a PolyGlue call. A Python implementation raises it to report a specific status, and any other exception reaches the caller as PROVIDER_FAILED.
class PolyGlueError(Exception):
    def __init__(self, status: PolyGlueStatus, message: str | None = None) -> None:
        if not isinstance(status, PolyGlueStatus) or status is PolyGlueStatus.OK:
            raise TypeError(f"PolyGlueError needs a failure status, not {status!r}")

        text = f"PolyGlue status {status.name} ({int(status)})"
        super().__init__(text if message is None else f"{text}: {message}")
        self.status = status
        self.message = message

    @staticmethod
    def check(code: int, message: str | None = None) -> None:
        if code != PolyGlueStatus.OK:
            raise PolyGlueError(PolyGlueStatus.of(code), message)
