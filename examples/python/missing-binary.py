from atelier.studio import Studio
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# Runs without the app binary on the import path. The first call fails with MISSING_BINARY and names the binary, and a later call fails the same way.
class MissingBinaryCheck:
    @staticmethod
    def failure() -> PolyGlueError:
        try:
            Studio.create("Hello")
        except PolyGlueError as error:
            return error

        raise AssertionError("Studio.create ran without the app binary")

    @staticmethod
    def run() -> None:
        first = MissingBinaryCheck.failure()
        second = MissingBinaryCheck.failure()

        if first.status is not PolyGlueStatus.MISSING_BINARY or "app binary atelier" not in str(first):
            raise AssertionError(f"Unexpected failure: {first.status.name}: {first}")

        if second.status is not PolyGlueStatus.MISSING_BINARY:
            raise AssertionError(f"A later call reported {second.status.name}")

        print(f"Missing app binary reported: {first}")


if __name__ == "__main__":
    MissingBinaryCheck.run()
