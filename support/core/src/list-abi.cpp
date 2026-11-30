#include <polyglue/list-capture.h>
#include <polyglue/value-capture.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>

#include "abi-helpers.hpp"
#include "value-validation.hpp"

struct polyglue_list_access {
    polyglue_bytes_view packed;
    std::uint64_t count;
};

namespace {

constexpr std::size_t word = sizeof(std::uint64_t);

std::uint64_t payload_limit(std::uint64_t count) noexcept {
    return count <= POLYGLUE_DEFAULT_MAX_VALUE_BYTES / sizeof(polyglue_bytes_view) ? POLYGLUE_DEFAULT_MAX_VALUE_BYTES - (count + 1) * word : 0;
}

polyglue_value_kind element_kind(polyglue_list_kind kind) noexcept {
    switch (kind) {
        case POLYGLUE_LIST_UTF8:
            return POLYGLUE_VALUE_UTF8;
        case POLYGLUE_LIST_BYTES:
            return POLYGLUE_VALUE_BYTES;
        default:
            return 0;
    }
}

std::uint64_t read_word(const std::uint8_t* source) noexcept {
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

void write_word(std::uint8_t* destination, std::uint64_t value) noexcept {
    if constexpr (std::endian::native == std::endian::little) {
        std::memcpy(destination, &value, word);
        return;
    }

    for (std::size_t index = 0; index < word; ++index) {
        destination[index] = static_cast<std::uint8_t>(value >> (index * 8));
    }
}

polyglue_status measure(polyglue_list_view view, polyglue_value_kind kind, const polyglue_token* owner, std::uint64_t& size) noexcept {
    if (payload_limit(view.count) == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    const auto descriptors = static_cast<std::size_t>(view.count * sizeof(polyglue_bytes_view));

    if (descriptors != 0) {
        if (!polyglue::abi::aligned(view.elements) || descriptors - 1 > std::numeric_limits<std::uintptr_t>::max() - reinterpret_cast<std::uintptr_t>(view.elements)) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        if (owner != nullptr && polyglue::abi::overlaps(owner, sizeof(*owner), view.elements, descriptors)) {
            return POLYGLUE_INVALID_ARGUMENT;
        }
    }

    size = (view.count + 1) * word;

    for (std::uint64_t index = 0; index < view.count; ++index) {
        const auto item = view.elements[index];
        const auto status = polyglue_value_validate(POLYGLUE_VALUE_BYTES, item);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (owner != nullptr && item.size != 0 && polyglue::abi::overlaps(owner, sizeof(*owner), item.data, static_cast<std::size_t>(item.size))) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        if (item.size > POLYGLUE_DEFAULT_MAX_VALUE_BYTES - size) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        if (kind == POLYGLUE_VALUE_UTF8 && polyglue::validate_value_payload(kind, item) != POLYGLUE_OK) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        size += item.size;
    }

    return POLYGLUE_OK;
}

polyglue_status pack(polyglue_list_view view, polyglue_value_kind element, std::span<std::uint8_t> output) noexcept {
    const auto table_size = (view.count + 1) * word;
    const auto payload = output.subspan(table_size);
    std::uint64_t end = 0;
    write_word(output.data(), view.count);

    for (std::uint64_t index = 0; index < view.count; ++index) {
        const auto item = view.elements[index];

        if (item.size > payload.size() - end) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        if (item.size != 0) {
            auto* const data = payload.data() + end;
            std::memcpy(data, item.data, static_cast<std::size_t>(item.size));
            const auto status = polyglue::validate_value_payload(element, {data, item.size});

            if (status != POLYGLUE_OK) {
                return status;
            }
        }

        end += item.size;
        write_word(output.data() + (index + 1) * word, end);
    }

    return end == payload.size() ? POLYGLUE_OK : POLYGLUE_INVALID_ARGUMENT;
}

}  // namespace

extern "C" polyglue_status POLYGLUE_CALL polyglue_list_payload_limit(std::uint64_t count, std::uint64_t* limit) {
    if (!polyglue::abi::aligned(limit)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto available = payload_limit(count);

    if (available == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    *limit = available;
    return POLYGLUE_OK;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_list_validate(polyglue_list_kind kind, polyglue_list_view view) {
    const auto element = element_kind(kind);
    std::uint64_t size = 0;
    return element == 0 ? POLYGLUE_INVALID_ARGUMENT : measure(view, element, nullptr, size);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_list_copy(polyglue_token scope, polyglue_list_kind kind, polyglue_list_view view, polyglue_token* owner) {
    const auto element = element_kind(kind);

    if (element == 0 || !polyglue::abi::empty_token_output(owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    std::uint64_t size = 0;
    const auto measured = measure(view, POLYGLUE_VALUE_BYTES, owner, size);

    if (measured != POLYGLUE_OK) {
        return measured;
    }

    struct Input {
        polyglue_list_view view;
        polyglue_value_kind element;
    };

    const Input input{view, element};
    const auto capture = [](const void* opaque, std::span<std::uint8_t> output) noexcept -> polyglue_status {
        const auto& [view, element] = *static_cast<const Input*>(opaque);
        return pack(view, element, output);
    };

    return polyglue::abi::call_runtime(&polyglue::Runtime::capture_value, scope, kind, size, capture, &input, *owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_list_read(polyglue_token owner, polyglue_list_kind kind, polyglue_list_reader reader, void* cookie) {
    if (reader == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    struct Reader {
        polyglue_list_reader read;
        void* cookie;
    };

    Reader reader_state{reader, cookie};
    const auto scoped = [](void* opaque, polyglue_bytes_view bytes) -> polyglue_status {
        const auto& [read, cookie] = *static_cast<const Reader*>(opaque);
        const polyglue_list_access access{bytes, read_word(bytes.data)};
        return read(cookie, &access);
    };

    return polyglue_list_read_packed(owner, kind, scoped, &reader_state);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_list_read_packed(polyglue_token owner, polyglue_list_kind kind, polyglue_value_reader reader, void* cookie) {
    if (reader == nullptr || element_kind(kind) == 0) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::read_value, owner, kind, reader, cookie);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_list_pack(polyglue_list_kind kind, polyglue_list_view view, polyglue_list_packed_allocator allocate, void* cookie) {
    const auto element = element_kind(kind);

    if (element == 0 || allocate == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    std::uint64_t size = 0;
    const auto measured = measure(view, POLYGLUE_VALUE_BYTES, nullptr, size);

    if (measured != POLYGLUE_OK) {
        return measured;
    }

    std::uint8_t* output = nullptr;
    const auto status = allocate(cookie, size, &output);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return output == nullptr ? POLYGLUE_INVALID_ARGUMENT : pack(view, element, {output, static_cast<std::size_t>(size)});
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_list_unpack(polyglue_list_kind kind, polyglue_bytes_view bytes, polyglue_list_reader reader, void* cookie) {
    const auto element = element_kind(kind);

    if (reader == nullptr || element == 0 || bytes.size < word || polyglue_value_validate(POLYGLUE_VALUE_BYTES, bytes) != POLYGLUE_OK) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto count = read_word(bytes.data);

    if (payload_limit(count) == 0) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto table_size = (count + 1) * word;

    if (table_size > bytes.size) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto payload_size = bytes.size - table_size;
    std::uint64_t start = 0;

    for (std::uint64_t index = 0; index < count; ++index) {
        const auto end = read_word(bytes.data + (index + 1) * word);

        if (end < start || end > payload_size || polyglue::validate_value_payload(element, {bytes.data + table_size + start, end - start}) != POLYGLUE_OK) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        start = end;
    }

    if (start != payload_size) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const polyglue_list_access access{bytes, count};
    return reader(cookie, &access);
}

extern "C" std::uint64_t POLYGLUE_CALL polyglue_list_count(const polyglue_list_access* access) {
    return access == nullptr ? 0 : access->count;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_list_get(const polyglue_list_access* access, std::uint64_t index, polyglue_bytes_view* item) {
    if (access == nullptr || index >= access->count || !polyglue::abi::aligned(item)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto packed = access->packed;

    if (polyglue::abi::overlaps(item, sizeof(*item), access, sizeof(*access)) || polyglue::abi::overlaps(item, sizeof(*item), packed.data, static_cast<std::size_t>(packed.size))) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto start = index == 0 ? 0 : read_word(packed.data + index * word);
    const auto end = read_word(packed.data + (index + 1) * word);
    const auto table_size = (access->count + 1) * word;
    *item = {start == end ? nullptr : packed.data + table_size + start, end - start};
    return POLYGLUE_OK;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_list_measure(polyglue_list_kind kind, polyglue_list_view view, std::uint64_t* total) {
    const auto element = element_kind(kind);

    if (element == 0) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    std::uint64_t size = 0;
    const auto status = measure(view, element, nullptr, size);

    if (status != POLYGLUE_OK || view.count == 0) {
        return status;
    }

    const auto bytes = size - (view.count + 1) * word;
    const auto reserve = view.count * sizeof(polyglue_bytes_view) + alignof(polyglue_bytes_view) - 1 + bytes;

    if (*total > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES || reserve > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES - *total) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    *total += reserve;
    return POLYGLUE_OK;
}

extern "C" polyglue_list_view POLYGLUE_CALL polyglue_list_capture(polyglue_list_view view, std::uint8_t** cursor) {
    if (view.count == 0) {
        return {};
    }

    constexpr auto alignment = alignof(polyglue_bytes_view);
    const auto remainder = reinterpret_cast<std::uintptr_t>(*cursor) % alignment;
    auto* const elements = reinterpret_cast<polyglue_bytes_view*>(*cursor + (alignment - remainder) % alignment);
    *cursor = reinterpret_cast<std::uint8_t*>(elements + view.count);

    for (std::uint64_t index = 0; index < view.count; ++index) {
        elements[index] = polyglue_value_capture(view.elements[index], cursor);
    }

    return {elements, view.count};
}
