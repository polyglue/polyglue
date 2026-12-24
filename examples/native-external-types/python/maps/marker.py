from collections.abc import Callable


# The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
class Marker:
    def __init__(self, title: str, on_tap: Callable[[], int]) -> None:
        self.title = title
        self.on_tap = on_tap

    def tap(self) -> int:
        return self.on_tap()
