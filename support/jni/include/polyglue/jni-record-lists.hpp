#ifndef POLYGLUE_JNI_RECORD_LISTS_HPP
#define POLYGLUE_JNI_RECORD_LISTS_HPP

#include <jni.h>
#include <polyglue/abi.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/jni-byte-arrays.hpp>
#include <polyglue/record-list-words.hpp>
#include <vector>

namespace polyglue::jni {

// A list of records, references or other owned elements crosses the JVM as one byte array in the packed layout of polyglue::detail::RecordListWords.
class RecordLists {
   public:
    template <typename Element, typename Read>
    static polyglue_status read(ByteArrays& references, std::size_t index, ByteArrays::Snapshot& snapshot, polyglue_status invalid, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Read read, const Element*& items, std::uint64_t& count) noexcept {
        const auto status = references.read(index, snapshot, invalid);

        if (status != POLYGLUE_OK) {
            return status;
        }

        std::shared_ptr<void> owner;
        const auto decoded = polyglue::detail::RecordListWords::decode<Element>(snapshot.view(), invalid, width, slots, slotCount, read, owner, items, count);

        if (decoded != POLYGLUE_OK) {
            return decoded;
        }

        try {
            snapshot.keep(std::move(owner));
            return POLYGLUE_OK;
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }
    }

    template <typename Write>
    static polyglue_status write(ByteArrays& references, std::size_t index, std::uint64_t count, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Write write) noexcept {
        try {
            std::vector<std::uint8_t> packed;
            const auto encoded = polyglue::detail::RecordListWords::encode(packed, count, width, slots, slotCount, write);

            if (encoded != POLYGLUE_OK) {
                return encoded;
            }

            return references.write(index, {packed.data(), packed.size()});
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }
    }
};

}  // namespace polyglue::jni

#endif
