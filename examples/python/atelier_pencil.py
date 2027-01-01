from atelier.brush import Brush


# A brush the Python printer puts on the shelves it returns.
class PythonPencil(Brush):
    def name(self) -> str:
        return "pencil"

    def formal_name(self, formal: bool) -> str:
        return "fine pencil" if formal else self.name()

    def paint(self, stroke: str) -> str:
        return f"pencil {stroke}"
