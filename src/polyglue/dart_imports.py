import re

# The names each support library declares, in the order an adapter imports them. An adapter imports a library only when its code names one of them, so an import can be neither missing nor unused.
SUPPORT_NAMES = {
    "result": r"Result<",
    "void_result": r"VoidResult<",
    "dart_bridge": r"(?:DartBridge|DartDispatch|DartStart|NativeReference|ProviderOwner)\b|(?:invokeAsync|invokeStaticAsync|readStream|writeStream)\(",
    "polyglue_exchange": r"PolyGlueExchange\b",
    "cancellation": r"CancellationToken\b",
    "polyglue_data": r"PolyGlueData\b",
    "polyglue_date": r"PolyGlueDate\b",
    "polyglue_duration": r"PolyGlueDuration\b",
    "polyglue_timestamp": r"PolyGlueTimestamp\b",
    "polyglue_uuid": r"PolyGlueUuid\b",
    "polyglue_weak_ref": r"PolyGlueWeakRef\b",
    "record_list_codec": r"RecordListCodec\b|(?:distinctMap|distinctSet)\(",
    "polyglue_binding": r"PolyGlueBinding\b",
    "polyglue_inherited": r"PolyGlueInherited\b",
    "scalar_values": r"(?:checkedInt|checkedBigInt|checkedFloat32|decodeBool|decodeInt|decodeBigInt|decodeFloat|encodeFloat)\(",
    "polyglue_error": r"(?:PolyGlueError|PolyGlueStatus)\b",
}
# The libraries whose names an adapter reads through a prefix, because they would hide names of the module.
PREFIXED_SUPPORT = {"polyglueArray": "scalar_arrays", "polyglueList": "value_lists"}
# Reading or writing one call word uses the index operator dart:ffi adds to pointers.
WORD_ACCESS = r"Pointer<|\b(?:input|output|item|itemWords|polyglueWords)(?:\.\.)?\["
TYPED_LISTS = r"\b(?:Uint|Int|Float)(?:8|16|32|64)List\b"
# The functions an adapter library declares for its interface or callback, before the interface name.
ADAPTER_FUNCTIONS = "dispatch|start|make|polyglueRead|polyglueWrite|polyglueAdopt|polyglueTransfer"


# The libraries the code of one generated adapter library names.
class DartImports:
    def __init__(self, code: str) -> None:
        # Documentation and symbol names inside quotes name no library.
        self.code = re.sub(r"^\s*///?.*$|'[^'\n]*'", "", code, flags=re.MULTILINE)

    def names(self, pattern: str) -> bool:
        return re.search(pattern, self.code) is not None

    def sdk(self) -> list[str]:
        return [library for library, pattern in (("ffi", WORD_ACCESS), ("typed_data", TYPED_LISTS)) if self.names(pattern)]

    def support(self) -> list[str]:
        return [library for library, pattern in SUPPORT_NAMES.items() if self.names(rf"\b(?:{pattern})")]

    def prefixed(self) -> dict[str, str]:
        return {prefix: library for prefix, library in PREFIXED_SUPPORT.items() if self.names(rf"\b{prefix}\.")}

    # The adapter names the type itself, such as in a signature.
    def declares(self, name: str) -> bool:
        return self.names(rf"\b{name}\b")

    # The adapter calls a function of the adapter library of another interface or callback.
    def adapts(self, name: str) -> bool:
        return self.names(rf"\b(?:{ADAPTER_FUNCTIONS}){name}(?:Proxy)?\b")
