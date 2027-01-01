from pairs.partner import Partner
from polyglue_support.status import PolyGlueStatus
from python_cases import FLOAT32, FLOAT64, INT8, INT16, INT32, INT64, UINT8, UINT16, UINT32, UINT64, PythonCases
from python_recorder import PythonRecorder


# Calls every operation of a partner from Python and records each passed case.
class PythonConsumer:
    def __init__(self, partner: Partner, provider: str) -> None:
        self.partner = partner
        self.recorder = PythonRecorder(provider)

    def verify(self) -> None:
        partner = self.partner
        self.recorder.run(PythonCases.BOOLEANS, partner.next_bool, partner.echo_bool)
        self.recorder.run(INT8, partner.next_int_8, partner.echo_int_8)
        self.recorder.run(INT16, partner.next_int_16, partner.echo_int_16)
        self.recorder.run(INT32, partner.next_int_32, partner.echo_int_32)
        self.recorder.run(INT64, partner.next_int_64, partner.echo_int_64)
        self.recorder.run(UINT8, partner.next_uint_8, partner.echo_uint_8)
        self.recorder.run(UINT16, partner.next_uint_16, partner.echo_uint_16)
        self.recorder.run(UINT32, partner.next_uint_32, partner.echo_uint_32)
        self.recorder.run(UINT64, partner.next_uint_64, partner.echo_uint_64)
        self.recorder.run(FLOAT32, partner.next_float_32, partner.echo_float_32)
        self.recorder.run(FLOAT64, partner.next_float_64, partner.echo_float_64)
        self.recorder.run(PythonCases.TEXTS, partner.next_text, partner.echo_text)
        self.recorder.run(PythonCases.BYTES, partner.next_bytes, partner.echo_bytes)
        self.verify_malformed_text()

    # Text without a UTF-8 form never reaches the provider, and a provider that returns it fails its call.
    def verify_malformed_text(self) -> None:
        sent = self.recorder.failure(lambda: self.partner.echo_text(PythonCases.MALFORMED_TEXT))
        received = self.recorder.failure(self.partner.malformed_text)
        self.recorder.require(sent == PolyGlueStatus.INVALID_ARGUMENT and received != PolyGlueStatus.OK, "strings.string.invalid-encoding", "invalid-values")
