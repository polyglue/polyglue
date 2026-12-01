from polyglue.native_type import NativeType
from polyglue.packed_list_layout import PackedListLayout
from polyglue.word_layout import WordLayout


# Kotlin passes a list of records, references or other owned elements, a set or a map as one packed byte array in a byte slot of its own.
class KotlinWordLayout(PackedListLayout):
    def byte_slots(self, native_type: NativeType) -> tuple[tuple[int, str, str], ...]:
        if native_type.record_element is not None and native_type.optional_payload is None or native_type.set_key is not None:
            return ((0, "", "POLYGLUE_LIST_RECORD"),)

        return WordLayout.byte_slots(self, native_type)
