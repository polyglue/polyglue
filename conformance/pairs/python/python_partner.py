from pairs.partner import Partner
from python_cases import FLOAT32, FLOAT64, INT8, INT16, INT32, INT64, UINT8, UINT16, UINT32, UINT64, PythonCases


# The partner that Python implements.
class PythonPartner(Partner):
    def next_bool(self, value: bool) -> bool:
        return PythonCases.follow(PythonCases.BOOLEANS, value)

    def next_int_8(self, value: int) -> int:
        return PythonCases.follow(INT8, value)

    def next_int_16(self, value: int) -> int:
        return PythonCases.follow(INT16, value)

    def next_int_32(self, value: int) -> int:
        return PythonCases.follow(INT32, value)

    def next_int_64(self, value: int) -> int:
        return PythonCases.follow(INT64, value)

    def next_uint_8(self, value: int) -> int:
        return PythonCases.follow(UINT8, value)

    def next_uint_16(self, value: int) -> int:
        return PythonCases.follow(UINT16, value)

    def next_uint_32(self, value: int) -> int:
        return PythonCases.follow(UINT32, value)

    def next_uint_64(self, value: int) -> int:
        return PythonCases.follow(UINT64, value)

    def next_float_32(self, value: float) -> float:
        return PythonCases.follow(FLOAT32, value)

    def next_float_64(self, value: float) -> float:
        return PythonCases.follow(FLOAT64, value)

    def next_text(self, value: str) -> str:
        return PythonCases.follow(PythonCases.TEXTS, value)

    def next_bytes(self, value: bytes) -> bytes:
        return PythonCases.follow(PythonCases.BYTES, value)

    def echo_bool(self, value: bool) -> bool:
        return value

    def echo_int_8(self, value: int) -> int:
        return value

    def echo_int_16(self, value: int) -> int:
        return value

    def echo_int_32(self, value: int) -> int:
        return value

    def echo_int_64(self, value: int) -> int:
        return value

    def echo_uint_8(self, value: int) -> int:
        return value

    def echo_uint_16(self, value: int) -> int:
        return value

    def echo_uint_32(self, value: int) -> int:
        return value

    def echo_uint_64(self, value: int) -> int:
        return value

    def echo_float_32(self, value: float) -> float:
        return value

    def echo_float_64(self, value: float) -> float:
        return value

    def echo_text(self, value: str) -> str:
        return value

    def echo_bytes(self, value: bytes) -> bytes:
        return value

    def malformed_text(self) -> str:
        return PythonCases.MALFORMED_TEXT
