from polyglue_support.native_binary import NativeBinary
from polyglue_support.reference import NativeReference, Token


# Observes one service slot until it is closed. The collector closes it, and release() closes it at once, after which no new signal starts.
class ServiceObservation(NativeReference):
    def __init__(self, token: Token) -> None:
        NativeReference.__init__(self, token, True, NativeBinary.open().service_observation_close)
