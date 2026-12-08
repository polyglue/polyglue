from atelier.api import Brush


# A brush the Python printer puts on the shelves it returns.
class PythonPencil(Brush):
    def name(self) -> str:
        return "pencil"

    def paint(self, stroke: str) -> str:
        return f"pencil {stroke}"
