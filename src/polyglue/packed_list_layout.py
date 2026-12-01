from polyglue.native_type import NativeType
from polyglue.word_layout import WordLayout

RECORD_LIST_SLOT = "POLYGLUE_RECORD_LIST"


# A word layout in which a list of records, optionals, lists or references, a set or a map crosses as one packed byte value, in the layout of polyglue::detail::RecordListWords.
class PackedListLayout(WordLayout):
    def byte_slots(self, native_type: NativeType) -> tuple[tuple[int, str, str], ...]:
        if native_type.record_element is not None or native_type.set_key is not None:
            return ((0, "", RECORD_LIST_SLOT),)

        return WordLayout.byte_slots(self, native_type)

    # The byte slot indices of a list element, in the order the packed layout writes them.
    def element_slots(self, element: NativeType) -> list[int]:
        return sorted({index for index, _, _ in self.byte_slots(element)})

    # A set element is its key, and a map entry is its key followed by its value.
    def entry_width(self, keyed: NativeType) -> int:
        key_width = self.width(keyed.set_key)
        return key_width + (self.width(keyed.map_value) if keyed.map_value is not None else 0)

    def entry_slots(self, keyed: NativeType) -> list[int]:
        key_slots = self.element_slots(keyed.set_key)
        value_slots = [] if keyed.map_value is None else [self.width(keyed.set_key) + index for index in self.element_slots(keyed.map_value)]
        return key_slots + value_slots
