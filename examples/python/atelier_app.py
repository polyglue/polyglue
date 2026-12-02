from atelier.api import Printer


# The app's label printer. The IDL names it, so the generated code creates it the first time any language uses the printer service.
class PythonPrinter(Printer):
    created = 0

    def __init__(self) -> None:
        PythonPrinter.created += 1

    def label(self, text: str) -> str:
        return f"[{text}]"
