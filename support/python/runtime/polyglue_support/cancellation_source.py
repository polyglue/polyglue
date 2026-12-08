from polyglue_support.cancellation_token import CancellationToken
from polyglue_support.error import PolyGlueError
from polyglue_support.native_binary import NativeBinary
from polyglue_support.reference import NativeReference


# Owns the right to request cancellation for the operations that observe its tokens. Cancelling is sticky and one-way. The collector releases the source, and release() releases it at once. Releasing never cancels, and its tokens keep observing after it is released.
class CancellationSource(NativeReference):
    def __init__(self) -> None:
        status, source = NativeBinary.open().cancel_source_create()
        PolyGlueError.check(status)
        NativeReference.__init__(self, source, True, NativeBinary.open().cancel_source_release)

    # A new token that observes this source. The collector releases it once nothing refers to it.
    def token(self) -> CancellationToken:
        status, token = NativeBinary.open().cancel_source_token(self.polyglue_token)
        PolyGlueError.check(status)
        return CancellationToken(token, True)

    # Requests cancellation once. Later calls change nothing.
    def cancel(self) -> None:
        PolyGlueError.check(NativeBinary.open().cancel_source_request(self.polyglue_token))
