from polyglue_support.data import PolyGlueData


# Bytes that count up from the first one.
class PythonBytes:
    @staticmethod
    def count(first: int, size: int) -> bytes:
        return bytes((first + index) % 256 for index in range(size))

    @staticmethod
    def create(first: int, size: int) -> PolyGlueData:
        data = PolyGlueData.allocate(size)
        data.write(PythonBytes.count(first, size))
        return data

    @staticmethod
    def are(data: PolyGlueData, first: int, size: int) -> bool:
        return data.to_bytes() == PythonBytes.count(first, size)
