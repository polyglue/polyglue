from polyglue.native_alias import NativeAlias
from polyglue.native_interface import NativeInterface
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.plan_renaming import rename_plan

# The names an app uses from the support, which the package of every module exports.
SUPPORT_TYPES = frozenset({"DartAttachment", "FieldValue", "PolyGlue", "PolyGlueData", "PolyGlueError", "PolyGlueErrorDetails", "PolyGlueNative", "PolyGlueStatus", "PolyGlueWeakRef", "Result", "Service", "ServiceRegistry", "VoidResult"})
# The names the codecs and the proxies use from the bridge of the support.
CODEC_TYPES = frozenset({"CallbackCodec", "EnumCodec", "ExternalCodec", "FlagsCodec", "InterfaceCodec", "ListCodec", "MapCodec", "OptionalCodec", "RecordCodec", "ResultCodec", "SetCodec", "StreamCodec", "VariantCodec", "VoidResultCodec", "WeakRefCodec"})
BRIDGE_TYPES = CODEC_TYPES | {"Codec", "Codecs", "ForeignInterface", "HostMethod", "Implementation", "Method", "Module", "Proxy", "Ticket"}
# Each library the generated files import, with the names they take from it.
LIBRARIES = {
    "dart:core": frozenset({"BigInt", "DateTime", "Deprecated", "Duration", "Future", "List", "Map", "Object", "Set", "Stream", "String", "Type"}),
    "dart:typed_data": frozenset({"Float32List", "Float64List", "Int16List", "Int32List", "Int64List", "Int8List", "Uint16List", "Uint32List", "Uint8List"}),
    "package:polyglue_support/bridge.dart": BRIDGE_TYPES,
    "package:polyglue_support/data_class.dart": frozenset({"DataClass"}),
    "package:polyglue_support/flags.dart": frozenset({"Flags"}),
    "package:polyglue_support/polyglue_support.dart": SUPPORT_TYPES,
}
# The types of Dart and of the support that a type of a module may share its name with.
SHARED_TYPES = frozenset(name for names in LIBRARIES.values() for name in names) - {"PolyGlue", "ServiceRegistry"}
# A type that shares its name carries this mark while its files are written, so the two never mix. It ends with a letter no identifier of a module can hold.
MARK = "polyglue\ua78f"


class DartTypeNames:
    @staticmethod
    def plan(plan: NativePlan) -> NativePlan:
        return rename_plan(plan, lambda value: DartTypeNames.marked(value.cpp_name) if isinstance(value, (NativeType, NativeInterface, NativeAlias)) else None)

    @staticmethod
    def marked(name: str) -> str:
        return MARK + name if name in SHARED_TYPES else name

    @staticmethod
    def public(text: str) -> str:
        return text.replace(MARK, "")

    # The class that converts a type of the module.
    @staticmethod
    def codec(name: str) -> str:
        return DartTypeNames.marked(f"{DartTypeNames.public(name)}Codec")

    # The class that calls an object of another language.
    @staticmethod
    def proxy(name: str) -> str:
        return f"{DartTypeNames.public(name)}Proxy"
