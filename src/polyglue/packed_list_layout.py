from polyglue.native_type import NativeType
from polyglue.word_layout import WordLayout

RECORD_LIST_SLOT = "POLYGLUE_RECORD_LIST"


# A word layout in which a list of records, optionals, lists or references crosses as one packed byte value, in the layout of polyglue::detail::RecordListWords.
class PackedListLayout(WordLayout):
    def byte_slots(self, native_type: NativeType) -> tuple[tuple[int, str, str], ...]:
        if native_type.record_element is not None:
            return ((0, "", RECORD_LIST_SLOT),)

        return WordLayout.byte_slots(self, native_type)

    # The byte slot indices of a list element, in the order the packed layout writes them.
    def element_slots(self, element: NativeType) -> list[int]:
        return sorted({index for index, _, _ in self.byte_slots(element)})
