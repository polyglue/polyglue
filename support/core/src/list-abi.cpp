#include <polyglue/list-capture.h>
#include <polyglue/value-capture.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>

#include "abi-boundary.hpp"
#include "core-functions.hpp"
#include "value-validation.hpp"

struct polyglue_list_access {
    polyglue::abi::BytesView packed;
    std::uint64_t count;
};

namespace polyglue {

// List packing measures and copies the elements of a list view into one word-indexed payload.
class ListAbi {
   public:
    static constexpr std::size_t word = sizeof(std::uint64_t);

    static std::uint64_t payloadLimit(std::uint64_t count) noexcept {
        return count <= abi::defaultMaxContainerElements ? abi::defaultMaxValueBytes - (count + 1) * word : 0;
    }

    static abi::ValueKind elementKind(abi::ListKind kind) noexcept {
        switch (kind) {
            case abi::listUtf8:
                return abi::valueUtf8;
            case abi::listBytes:
                return abi::valueBytes;
            default:
                return 0;
        }
    }

    static std::uint64_t readWord(const std::uint8_t* source) noexcept {
        std::uint64_t value = 0;

        if constexpr (std::endian::native == std::endian::little) {
            std::memcpy(&value, source, word);
            return value;
        }

        for (std::size_t index = 0; index < word; ++index) {
            value |= static_cast<std::uint64_t>(source[index]) << (index * 8);
        }

        return value;
    }

    static void writeWord(std::uint8_t* destination, std::uint64_t value) noexcept {
        if constexpr (std::endian::native == std::endian::little) {
            std::memcpy(destination, &value, word);
            return;
        }

        for (std::size_t index = 0; index < word; ++index) {
            destination[index] = static_cast<std::uint8_t>(value >> (index * 8));
        }
    }

    static Status measure(abi::ListView view, abi::ValueKind kind, const abi::Token* owner, std::uint64_t& size) noexcept {
        if (payloadLimit(view.count) == 0) {
            return Status::ResourceExhausted;
        }

        const auto descriptors = static_cast<std::size_t>(view.count * sizeof(abi::BytesView));

        if (descriptors != 0) {
            if (!polyglue::AbiBoundary::aligned(view.elements) || descriptors - 1 > std::numeric_limits<std::uintptr_t>::max() - reinterpret_cast<std::uintptr_t>(view.elements)) {
                return Status::InvalidArgument;
            }

            if (owner != nullptr && polyglue::AbiBoundary::overlaps(owner, sizeof(*owner), view.elements, descriptors)) {
                return Status::InvalidArgument;
            }
        }

        size = (view.count + 1) * word;

        for (std::uint64_t index = 0; index < view.count; ++index) {
            const auto item = view.elements[index];
            const auto status = static_cast<Status>(CoreFunctions::valueValidate(abi::valueBytes, item));

            if (status != Status::Ok) {
                return status;
            }

            if (owner != nullptr && item.size != 0 && polyglue::AbiBoundary::overlaps(owner, sizeof(*owner), item.data, static_cast<std::size_t>(item.size))) {
                return Status::InvalidArgument;
            }

            if (item.size > abi::defaultMaxValueBytes - size) {
                return Status::ResourceExhausted;
            }

            if (kind == abi::valueUtf8 && polyglue::ValueValidation::validatePayload(kind, item) != polyglue::Status::Ok) {
                return Status::InvalidArgument;
            }

            size += item.size;
        }

        return Status::Ok;
    }

    static Status pack(abi::ListView view, abi::ValueKind element, std::span<std::uint8_t> output) noexcept {
        const auto tableSize = (view.count + 1) * word;
        const auto payload = output.subspan(tableSize);
        std::uint64_t end = 0;
        writeWord(output.data(), view.count);

        for (std::uint64_t index = 0; index < view.count; ++index) {
            const auto item = view.elements[index];

            if (item.size > payload.size() - end) {
                return Status::InvalidArgument;
            }

            if (item.size != 0) {
                auto* const data = payload.data() + end;
                std::memcpy(data, item.data, static_cast<std::size_t>(item.size));
                const auto status = polyglue::ValueValidation::validatePayload(element, {data, item.size});

                if (status != polyglue::Status::Ok) {
                    return status;
                }
            }

            end += item.size;
            writeWord(output.data() + (index + 1) * word, end);
        }

        return end == payload.size() ? Status::Ok : Status::InvalidArgument;
    }
};

}  // namespace polyglue

using polyglue::ListAbi;

polyglue::abi::Status polyglue::CoreFunctions::listPayloadLimit(std::uint64_t count, std::uint64_t* limit) {
    if (!polyglue::AbiBoundary::aligned(limit)) {
        return polyglue::Status::InvalidArgument;
    }

    const auto available = ListAbi::payloadLimit(count);

    if (available == 0) {
        return polyglue::Status::ResourceExhausted;
    }

    *limit = available;
    return polyglue::Status::Ok;
}

polyglue::abi::Status polyglue::CoreFunctions::listValidate(polyglue::abi::ListKind kind, polyglue::abi::ListView view) {
    const auto element = ListAbi::elementKind(kind);
    std::uint64_t size = 0;
    return element == 0 ? polyglue::Status::InvalidArgument : ListAbi::measure(view, element, nullptr, size);
}

polyglue::abi::Status polyglue::CoreFunctions::listCopy(polyglue::abi::Token scope, polyglue::abi::ListKind kind, polyglue::abi::ListView view, polyglue::abi::Token* owner) {
    const auto element = ListAbi::elementKind(kind);

    if (element == 0 || !polyglue::AbiBoundary::emptyTokenOutput(owner)) {
        return polyglue::Status::InvalidArgument;
    }

    std::uint64_t size = 0;
    const auto measured = ListAbi::measure(view, polyglue::abi::valueBytes, owner, size);

    if (measured != polyglue::Status::Ok) {
        return measured;
    }

    struct Input {
        polyglue::abi::ListView view;
        polyglue::abi::ValueKind element;
    };

    const Input input{view, element};
    const auto capture = [](const void* opaque, std::span<std::uint8_t> output) noexcept -> polyglue::Status {
        const auto& [view, element] = *static_cast<const Input*>(opaque);
        return ListAbi::pack(view, element, output);
    };

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::captureValue, scope, kind, size, capture, &input, *owner);
}

polyglue::abi::Status polyglue::CoreFunctions::listRead(polyglue::abi::Token owner, polyglue::abi::ListKind kind, polyglue::abi::ListReader reader, void* cookie) {
    if (reader == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    struct Reader {
        polyglue::abi::ListReader read;
        void* cookie;
    };

    Reader readerState{reader, cookie};
    const auto scoped = [](void* opaque, polyglue::abi::BytesView bytes) -> polyglue::abi::Status {
        const auto& [read, cookie] = *static_cast<const Reader*>(opaque);
        const polyglue::abi::ListAccess access{bytes, ListAbi::readWord(bytes.data)};
        return read(cookie, &access);
    };

    return polyglue::CoreFunctions::listReadPacked(owner, kind, scoped, &readerState);
}

polyglue::abi::Status polyglue::CoreFunctions::listReadPacked(polyglue::abi::Token owner, polyglue::abi::ListKind kind, polyglue::abi::ValueReader reader, void* cookie) {
    if (reader == nullptr || ListAbi::elementKind(kind) == 0) {
        return polyglue::Status::InvalidArgument;
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::readValue, owner, kind, reader, cookie);
}

polyglue::abi::Status polyglue::CoreFunctions::listPack(polyglue::abi::ListKind kind, polyglue::abi::ListView view, polyglue::abi::ListPackedAllocator allocate, void* cookie) {
    const auto element = ListAbi::elementKind(kind);

    if (element == 0 || allocate == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    std::uint64_t size = 0;
    const auto measured = ListAbi::measure(view, polyglue::abi::valueBytes, nullptr, size);

    if (measured != polyglue::Status::Ok) {
        return measured;
    }

    std::uint8_t* output = nullptr;
    const auto status = allocate(cookie, size, &output);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    return output == nullptr ? polyglue::Status::InvalidArgument : ListAbi::pack(view, element, {output, static_cast<std::size_t>(size)});
}

polyglue::abi::Status polyglue::CoreFunctions::listUnpack(polyglue::abi::ListKind kind, polyglue::abi::BytesView bytes, polyglue::abi::ListReader reader, void* cookie) {
    const auto element = ListAbi::elementKind(kind);

    if (reader == nullptr || element == 0 || bytes.size < ListAbi::word || polyglue::CoreFunctions::valueValidate(polyglue::abi::valueBytes, bytes) != polyglue::Status::Ok) {
        return polyglue::Status::InvalidArgument;
    }

    const auto count = ListAbi::readWord(bytes.data);

    if (ListAbi::payloadLimit(count) == 0) {
        return polyglue::Status::InvalidArgument;
    }

    const auto tableSize = (count + 1) * ListAbi::word;

    if (tableSize > bytes.size) {
        return polyglue::Status::InvalidArgument;
    }

    const auto payloadSize = bytes.size - tableSize;
    std::uint64_t start = 0;

    for (std::uint64_t index = 0; index < count; ++index) {
        const auto end = ListAbi::readWord(bytes.data + (index + 1) * ListAbi::word);

        if (end < start || end > payloadSize || polyglue::ValueValidation::validatePayload(element, {bytes.data + tableSize + start, end - start}) != polyglue::Status::Ok) {
            return polyglue::Status::InvalidArgument;
        }

        start = end;
    }

    if (start != payloadSize) {
        return polyglue::Status::InvalidArgument;
    }

    const polyglue::abi::ListAccess access{bytes, count};
    return reader(cookie, &access);
}

extern "C" std::uint64_t POLYGLUE_CALL polyglue_list_count(const polyglue_list_access* access) {
    return access == nullptr ? 0 : access->count;
}

polyglue::abi::Status polyglue::CoreFunctions::listGet(const polyglue::abi::ListAccess* access, std::uint64_t index, polyglue::abi::BytesView* item) {
    if (access == nullptr || index >= access->count || !polyglue::AbiBoundary::aligned(item)) {
        return polyglue::Status::InvalidArgument;
    }

    const auto packed = access->packed;

    if (polyglue::AbiBoundary::overlaps(item, sizeof(*item), access, sizeof(*access)) || polyglue::AbiBoundary::overlaps(item, sizeof(*item), packed.data, static_cast<std::size_t>(packed.size))) {
        return polyglue::Status::InvalidArgument;
    }

    const auto start = index == 0 ? 0 : ListAbi::readWord(packed.data + index * ListAbi::word);
    const auto end = ListAbi::readWord(packed.data + (index + 1) * ListAbi::word);
    const auto tableSize = (access->count + 1) * ListAbi::word;
    *item = {start == end ? nullptr : packed.data + tableSize + start, end - start};
    return polyglue::Status::Ok;
}

polyglue::abi::Status polyglue::CoreFunctions::listMeasure(polyglue::abi::ListKind kind, polyglue::abi::ListView view, std::uint64_t* total) {
    const auto element = ListAbi::elementKind(kind);

    if (element == 0 || !polyglue::AbiBoundary::aligned(total)) {
        return polyglue::Status::InvalidArgument;
    }

    std::uint64_t size = 0;
    const auto status = ListAbi::measure(view, element, nullptr, size);

    if (status != polyglue::Status::Ok || view.count == 0) {
        return status;
    }

    const auto bytes = size - (view.count + 1) * ListAbi::word;
    const auto reserve = view.count * sizeof(polyglue::abi::BytesView) + alignof(polyglue::abi::BytesView) - 1 + bytes;

    if (*total > polyglue::abi::defaultMaxConversionBytes || reserve > polyglue::abi::defaultMaxConversionBytes - *total) {
        return polyglue::Status::ResourceExhausted;
    }

    *total += reserve;
    return polyglue::Status::Ok;
}

extern "C" polyglue_list_view POLYGLUE_CALL polyglue_list_capture(polyglue_list_view view, std::uint8_t** cursor) {
    if (view.count == 0) {
        return {};
    }

    constexpr auto alignment = alignof(polyglue::abi::BytesView);
    const auto remainder = reinterpret_cast<std::uintptr_t>(*cursor) % alignment;
    auto* const elements = reinterpret_cast<polyglue::abi::BytesView*>(*cursor + (alignment - remainder) % alignment);
    *cursor = reinterpret_cast<std::uint8_t*>(elements + view.count);

    for (std::uint64_t index = 0; index < view.count; ++index) {
        elements[index] = polyglue_value_capture(view.elements[index], cursor);
    }

    return {elements, view.count};
}
