#ifndef POLYGLUE_CPP_LIST_VALUE_HPP
#define POLYGLUE_CPP_LIST_VALUE_HPP

#include <polyglue/list-capture.h>
#include <polyglue/value-capture.h>

#include <cstdint>
#include <new>
#include <polyglue/value.hpp>
#include <string>
#include <type_traits>
#include <vector>

namespace polyglue {

class ListValue {
   public:
    template <typename Element>
    pg_list_view view(const std::vector<Element>& values) {
        static_assert(supported<Element>);

        if (values.empty()) {
            return {};
        }

        reserve(values.size(), sizeof(pg_bytes_view));
        auto& descriptors = buffers_.emplace_back();
        descriptors.reserve(values.size());

        for (const auto& element : values) {
            descriptors.push_back(Value::view(element));
        }

        return {descriptors.data(), descriptors.size()};
    }

    pg_array_view view(const std::vector<bool>& values) {
        if (values.empty()) {
            return {};
        }

        reserve(values.size(), 1);
        auto& bytes = boolean_buffers_.emplace_back();
        bytes.reserve(values.size());

        for (const bool element : values) {
            bytes.push_back(element ? 1 : 0);
        }

        return {bytes.data(), bytes.size()};
    }

    template <typename Element>
    static std::vector<Element> copy(pg_list_view view) {
        const auto status = pg_list_validate(kind<Element>(), view);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }

        std::vector<Element> result;
        result.reserve(static_cast<std::size_t>(view.count));

        for (std::uint64_t index = 0; index < view.count; ++index) {
            result.push_back(element<Element>(view.elements[index]));
        }

        return result;
    }

    template <typename Element>
    static std::vector<Element> copy(pg_token owner) {
        std::vector<Element> result;
        const auto read = [](void* cookie, const pg_list_access* access) noexcept -> pg_status {
            try {
                auto& output = *static_cast<std::vector<Element>*>(cookie);
                const auto count = pg_list_count(access);
                output.reserve(static_cast<std::size_t>(count));

                for (std::uint64_t index = 0; index < count; ++index) {
                    pg_bytes_view item{};
                    const auto status = pg_list_get(access, index, &item);

                    if (status != PG_OK) {
                        return status;
                    }

                    output.push_back(element<Element>(item));
                }

                return PG_OK;
            } catch (const std::bad_alloc&) {
                return PG_RESOURCE_EXHAUSTED;
            } catch (...) {
                return PG_INVALID_DESCRIPTOR;
            }
        };
        const auto status = pg_list_read(owner, kind<Element>(), read, &result);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }

        return result;
    }

   private:
    void reserve(std::size_t count, std::size_t width) {
        if (count > PG_DEFAULT_MAX_VALUE_BYTES / width || count > (PG_DEFAULT_MAX_CONVERSION_BYTES - bytes_) / width) {
            throw RuntimeError(PG_RESOURCE_EXHAUSTED);
        }

        bytes_ += count * width;
    }

    template <typename Element>
    static constexpr bool supported = std::is_same_v<Element, std::string> || std::is_same_v<Element, std::vector<std::uint8_t>>;

    template <typename Element>
    static consteval pg_list_kind kind() {
        static_assert(supported<Element>);
        return std::is_same_v<Element, std::string> ? PG_LIST_UTF8 : PG_LIST_BYTES;
    }

    template <typename Element>
    static Element element(pg_bytes_view item) {
        if constexpr (std::is_same_v<Element, std::string>) {
            return Value::text(item);
        } else {
            return Value::bytes(item);
        }
    }

    std::vector<std::vector<pg_bytes_view>> buffers_;
    std::vector<std::vector<std::uint8_t>> boolean_buffers_;
    std::uint64_t bytes_{};
};

}  // namespace polyglue

#endif
