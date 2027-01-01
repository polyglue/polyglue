from enum import Enum


class ChunkKind(Enum):
    IMPORT = "import"
    DECLARATION = "declaration"
    # A method that a page shows without the class around it.
    METHOD = "method"
    STATEMENT = "statement"
