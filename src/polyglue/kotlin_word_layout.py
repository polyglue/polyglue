from polyglue.native_type import NativeType
from polyglue.word_layout import WordLayout


# Kotlin passes a list of records, references or other owned elements as one packed byte array in a byte slot of its own.
class KotlinWordLayout(WordLayout):
    def byte_slots(self, native_type: NativeType) -> tuple[tuple[int, str, str], ...]:
        if native_type.record_element is not None and native_type.optional_payload is None:
            return ((0, "", "POLYGLUE_LIST_RECORD"),)

        return super().byte_slots(native_type)
