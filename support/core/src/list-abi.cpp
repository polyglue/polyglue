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

struct pg_list_access {
    pg_bytes_view packed;
    std::uint64_t count;
};

namespace {

constexpr std::size_t word = sizeof(std::uint64_t);

std::uint64_t payload_limit(std::uint64_t count) noexcept {
    return count <= PG_DEFAULT_MAX_VALUE_BYTES / sizeof(pg_bytes_view) ? PG_DEFAULT_MAX_VALUE_BYTES - (count + 1) * word : 0;
}

pg_value_kind element_kind(pg_list_kind kind) noexcept {
    switch (kind) {
        case PG_LIST_UTF8:
            return PG_VALUE_UTF8;
        case PG_LIST_BYTES:
            return PG_VALUE_BYTES;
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

pg_status measure(pg_list_view view, pg_value_kind kind, const pg_token* owner, std::uint64_t& size) noexcept {
    if (payload_limit(view.count) == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    const auto descriptors = static_cast<std::size_t>(view.count * sizeof(pg_bytes_view));

    if (descriptors != 0) {
        if (!polyglue::abi::aligned(view.elements) || descriptors - 1 > std::numeric_limits<std::uintptr_t>::max() - reinterpret_cast<std::uintptr_t>(view.elements)) {
            return PG_INVALID_ARGUMENT;
        }

        if (owner != nullptr && polyglue::abi::overlaps(owner, sizeof(*owner), view.elements, descriptors)) {
            return PG_INVALID_ARGUMENT;
        }
    }

    size = (view.count + 1) * word;

    for (std::uint64_t index = 0; index < view.count; ++index) {
        const auto item = view.elements[index];
        const auto status = pg_value_validate(PG_VALUE_BYTES, item);

        if (status != PG_OK) {
            return status;
        }

        if (owner != nullptr && item.size != 0 && polyglue::abi::overlaps(owner, sizeof(*owner), item.data, static_cast<std::size_t>(item.size))) {
            return PG_INVALID_ARGUMENT;
        }

        if (item.size > PG_DEFAULT_MAX_VALUE_BYTES - size) {
            return PG_RESOURCE_EXHAUSTED;
        }

        if (kind == PG_VALUE_UTF8 && polyglue::validate_value_payload(kind, item) != PG_OK) {
            return PG_INVALID_ARGUMENT;
        }

        size += item.size;
    }

    return PG_OK;
}

pg_status pack(pg_list_view view, pg_value_kind element, std::span<std::uint8_t> output) noexcept {
    const auto table_size = (view.count + 1) * word;
    const auto payload = output.subspan(table_size);
    std::uint64_t end = 0;
    write_word(output.data(), view.count);

    for (std::uint64_t index = 0; index < view.count; ++index) {
        const auto item = view.elements[index];

        if (item.size > payload.size() - end) {
            return PG_INVALID_ARGUMENT;
        }

        if (item.size != 0) {
            auto* const data = payload.data() + end;
            std::memcpy(data, item.data, static_cast<std::size_t>(item.size));
            const auto status = polyglue::validate_value_payload(element, {data, item.size});

            if (status != PG_OK) {
                return status;
            }
        }

        end += item.size;
        write_word(output.data() + (index + 1) * word, end);
    }

    return end == payload.size() ? PG_OK : PG_INVALID_ARGUMENT;
}

}  // namespace

extern "C" pg_status PG_CALL pg_list_payload_limit(std::uint64_t count, std::uint64_t* limit) {
    if (!polyglue::abi::aligned(limit)) {
        return PG_INVALID_ARGUMENT;
    }

    const auto available = payload_limit(count);

    if (available == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    *limit = available;
    return PG_OK;
}

extern "C" pg_status PG_CALL pg_list_validate(pg_list_kind kind, pg_list_view view) {
    const auto element = element_kind(kind);
    std::uint64_t size = 0;
    return element == 0 ? PG_INVALID_ARGUMENT : measure(view, element, nullptr, size);
}

extern "C" pg_status PG_CALL pg_list_copy(pg_token scope, pg_list_kind kind, pg_list_view view, pg_token* owner) {
    const auto element = element_kind(kind);

    if (element == 0 || !polyglue::abi::empty_token_output(owner)) {
        return PG_INVALID_ARGUMENT;
    }

    std::uint64_t size = 0;
    const auto measured = measure(view, PG_VALUE_BYTES, owner, size);

    if (measured != PG_OK) {
        return measured;
    }

    struct Input {
        pg_list_view view;
        pg_value_kind element;
    };

    const Input input{view, element};
    const auto capture = [](const void* opaque, std::span<std::uint8_t> output) noexcept -> pg_status {
        const auto& [view, element] = *static_cast<const Input*>(opaque);
        return pack(view, element, output);
    };

    return polyglue::abi::call_runtime(&polyglue::Runtime::capture_value, scope, kind, size, capture, &input, *owner);
}

extern "C" pg_status PG_CALL pg_list_read(pg_token owner, pg_list_kind kind, pg_list_reader reader, void* cookie) {
    if (reader == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    struct Reader {
        pg_list_reader read;
        void* cookie;
    };

    Reader reader_state{reader, cookie};
    const auto scoped = [](void* opaque, pg_bytes_view bytes) -> pg_status {
        const auto& [read, cookie] = *static_cast<const Reader*>(opaque);
        const pg_list_access access{bytes, read_word(bytes.data)};
        return read(cookie, &access);
    };

    return pg_list_read_packed(owner, kind, scoped, &reader_state);
}

extern "C" pg_status PG_CALL pg_list_read_packed(pg_token owner, pg_list_kind kind, pg_value_reader reader, void* cookie) {
    if (reader == nullptr || element_kind(kind) == 0) {
        return PG_INVALID_ARGUMENT;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::read_value, owner, kind, reader, cookie);
}

extern "C" pg_status PG_CALL pg_list_pack(pg_list_kind kind, pg_list_view view, pg_list_packed_allocator allocate, void* cookie) {
    const auto element = element_kind(kind);

    if (element == 0 || allocate == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    std::uint64_t size = 0;
    const auto measured = measure(view, PG_VALUE_BYTES, nullptr, size);

    if (measured != PG_OK) {
        return measured;
    }

    std::uint8_t* output = nullptr;
    const auto status = allocate(cookie, size, &output);

    if (status != PG_OK) {
        return status;
    }

    return output == nullptr ? PG_INVALID_ARGUMENT : pack(view, element, {output, static_cast<std::size_t>(size)});
}

extern "C" pg_status PG_CALL pg_list_unpack(pg_list_kind kind, pg_bytes_view bytes, pg_list_reader reader, void* cookie) {
    const auto element = element_kind(kind);

    if (reader == nullptr || element == 0 || bytes.size < word || pg_value_validate(PG_VALUE_BYTES, bytes) != PG_OK) {
        return PG_INVALID_ARGUMENT;
    }

    const auto count = read_word(bytes.data);

    if (payload_limit(count) == 0) {
        return PG_INVALID_ARGUMENT;
    }

    const auto table_size = (count + 1) * word;

    if (table_size > bytes.size) {
        return PG_INVALID_ARGUMENT;
    }

    const auto payload_size = bytes.size - table_size;
    std::uint64_t start = 0;

    for (std::uint64_t index = 0; index < count; ++index) {
        const auto end = read_word(bytes.data + (index + 1) * word);

        if (end < start || end > payload_size || polyglue::validate_value_payload(element, {bytes.data + table_size + start, end - start}) != PG_OK) {
            return PG_INVALID_ARGUMENT;
        }

        start = end;
    }

    if (start != payload_size) {
        return PG_INVALID_ARGUMENT;
    }

    const pg_list_access access{bytes, count};
    return reader(cookie, &access);
}

extern "C" std::uint64_t PG_CALL pg_list_count(const pg_list_access* access) {
    return access == nullptr ? 0 : access->count;
}

extern "C" pg_status PG_CALL pg_list_get(const pg_list_access* access, std::uint64_t index, pg_bytes_view* item) {
    if (access == nullptr || index >= access->count || !polyglue::abi::aligned(item)) {
        return PG_INVALID_ARGUMENT;
    }

    const auto packed = access->packed;

    if (polyglue::abi::overlaps(item, sizeof(*item), access, sizeof(*access)) || polyglue::abi::overlaps(item, sizeof(*item), packed.data, static_cast<std::size_t>(packed.size))) {
        return PG_INVALID_ARGUMENT;
    }

    const auto start = index == 0 ? 0 : read_word(packed.data + index * word);
    const auto end = read_word(packed.data + (index + 1) * word);
    const auto table_size = (access->count + 1) * word;
    *item = {start == end ? nullptr : packed.data + table_size + start, end - start};
    return PG_OK;
}

extern "C" pg_status PG_CALL pg_list_measure(pg_list_kind kind, pg_list_view view, std::uint64_t* total) {
    const auto element = element_kind(kind);

    if (element == 0) {
        return PG_INVALID_ARGUMENT;
    }

    std::uint64_t size = 0;
    const auto status = measure(view, element, nullptr, size);

    if (status != PG_OK || view.count == 0) {
        return status;
    }

    const auto bytes = size - (view.count + 1) * word;
    const auto reserve = view.count * sizeof(pg_bytes_view) + alignof(pg_bytes_view) - 1 + bytes;

    if (*total > PG_DEFAULT_MAX_CONVERSION_BYTES || reserve > PG_DEFAULT_MAX_CONVERSION_BYTES - *total) {
        return PG_RESOURCE_EXHAUSTED;
    }

    *total += reserve;
    return PG_OK;
}

extern "C" pg_list_view PG_CALL pg_list_capture(pg_list_view view, std::uint8_t** cursor) {
    if (view.count == 0) {
        return {};
    }

    constexpr auto alignment = alignof(pg_bytes_view);
    const auto remainder = reinterpret_cast<std::uintptr_t>(*cursor) % alignment;
    auto* const elements = reinterpret_cast<pg_bytes_view*>(*cursor + (alignment - remainder) % alignment);
    *cursor = reinterpret_cast<std::uint8_t*>(elements + view.count);

    for (std::uint64_t index = 0; index < view.count; ++index) {
        elements[index] = pg_value_capture(view.elements[index], cursor);
    }

    return {elements, view.count};
}
