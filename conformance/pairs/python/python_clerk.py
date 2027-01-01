from pairs.clerk import Clerk


# The clerk that Python implements.
class PythonClerk(Clerk):
    def __init__(self, number: int) -> None:
        self.number = number

    def name(self) -> str:
        return f"python:{self.number}"
