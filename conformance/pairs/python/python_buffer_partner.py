from pairs.buffer_partner import BufferPartner
from polyglue_support.data import PolyGlueData
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus
from python_bytes import PythonBytes
from python_gate import PythonGate


# The partner that Python implements for views and shared bytes.
class PythonBufferPartner(BufferPartner):
    def __init__(self) -> None:
        self.gate = PythonGate()
        self.view: PolyGlueData | None = None
        self.stored: PolyGlueData | None = None

    def checksum(self, data: PolyGlueData) -> int:
        self.view = data
        return sum(data.to_bytes())

    def reads_old_view(self) -> bool:
        try:
            PythonBufferPartner.present(self.view).to_bytes()
        except PolyGlueError as error:
            if error.status != PolyGlueStatus.STALE_HANDLE:
                raise

            return False

        return True

    def advance(self, data: PolyGlueData) -> None:
        data.write(bytes((byte + 1) % 256 for byte in data.to_bytes()))

    def keep(self, data: PolyGlueData) -> None:
        self.drop()
        self.stored = data

    def keep_slice(self, data: PolyGlueData, offset: int, length: int) -> None:
        self.drop()
        self.stored = data.slice(offset, length)
        data.release()

    def kept(self) -> PolyGlueData:
        return PythonBufferPartner.present(self.stored)

    def drop(self) -> None:
        if self.stored is not None:
            self.stored.release()

        self.stored = None

    def create(self, first: int, size: int) -> PolyGlueData:
        self.keep(PythonBytes.create(first, size))
        return self.kept()

    async def sum_when_open(self, data: PolyGlueData) -> int:
        await self.gate.passed()
        total = sum(data.to_bytes())
        data.release()
        return total

    def open(self) -> None:
        self.gate.open()

    @staticmethod
    def present(data: PolyGlueData | None) -> PolyGlueData:
        if data is None:
            raise RuntimeError("The Python partner holds no bytes")

        return data
