#ifndef POLYGLUE_CPP_LIST_VALUE_HPP
#define POLYGLUE_CPP_LIST_VALUE_HPP

#include <polyglue/array.h>
#include <polyglue/list-capture.h>
#include <polyglue/value-capture.h>
#include <polyglue/status-code.hpp>

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <polyglue/value.hpp>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue::detail {

class ListValue {
   public:
    template <typename Element>
    polyglue_list_view view(const std::vector<Element>& values) {
        static_assert(supported<Element>);

        if (values.empty()) {
            return {};
        }

        reserve(values.size(), sizeof(polyglue_bytes_view));
        auto& descriptors = buffers.emplace_back();
        descriptors.reserve(values.size());

        for (const auto& element : values) {
            descriptors.push_back(Value::view(element));
        }

        return {descriptors.data(), descriptors.size()};
    }

    polyglue_array_view view(const std::vector<bool>& values) {
        if (values.empty()) {
            return {};
        }

        reserve(values.size(), 1);
        auto& bytes = booleanBuffers.emplace_back();
        bytes.reserve(values.size());

        for (const bool element : values) {
            bytes.push_back(element ? 1 : 0);
        }

        return {bytes.data(), bytes.size()};
    }

    // Encodes any sized range, such as a vector, a set or a map, into one owned element array.
    template <typename Storage, typename Values, typename Encode>
    polyglue_array_view viewNominal(const Values& values, Encode encode) {
        if (values.empty()) {
            return {};
        }

        reserve(values.size(), sizeof(Storage));
        std::unique_ptr<void, decltype(&std::free)> storage(std::malloc(values.size() * sizeof(Storage)), std::free);

        if (!storage) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        auto* output = static_cast<Storage*>(storage.get());
        std::size_t index = 0;

        for (const auto& value : values) {
            output[index++] = encode(value);
        }

        nominalBuffers.push_back(std::move(storage));
        return {output, values.size()};
    }

    template <typename Storage, typename Element, auto Decode>
    static std::vector<Element> copyNominal(polyglue_array_view view, polyglue_scalar_kind kind) {
        const auto status = StatusCode::from(polyglue_array_validate(kind, view));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return materializeNominal<Storage, Element, Decode>(view);
    }

    template <typename Storage, typename Element, auto Decode>
    static std::vector<Element> copyNominal(polyglue_token owner, polyglue_scalar_kind kind) {
        std::vector<Element> result;
        const auto reader = [](void* cookie, polyglue_array_view view) noexcept -> polyglue_status {
            try {
                *static_cast<std::vector<Element>*>(cookie) = materializeNominal<Storage, Element, Decode>(view);
                return StatusCode::code(Status::Ok);
            } catch (const RuntimeError& error) {
                return StatusCode::code(error.status());
            } catch (const std::bad_alloc&) {
                return StatusCode::code(Status::ResourceExhausted);
            } catch (...) {
                return StatusCode::code(Status::InternalError);
            }
        };
        const auto status = StatusCode::from(polyglue_array_read(owner, kind, reader, &result));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return result;
    }

    template <typename Element>
    static std::vector<Element> copy(polyglue_list_view view) {
        const auto status = StatusCode::from(polyglue_list_validate(kind<Element>(), view));

        if (status != Status::Ok) {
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
    static std::vector<Element> copy(polyglue_token owner) {
        std::vector<Element> result;
        const auto read = [](void* cookie, const polyglue_list_access* access) noexcept -> polyglue_status {
            try {
                auto& output = *static_cast<std::vector<Element>*>(cookie);
                const auto count = polyglue_list_count(access);
                output.reserve(static_cast<std::size_t>(count));

                for (std::uint64_t index = 0; index < count; ++index) {
                    polyglue_bytes_view item{};
                    const auto status = StatusCode::from(polyglue_list_get(access, index, &item));

                    if (status != Status::Ok) {
                        return StatusCode::code(status);
                    }

                    output.push_back(element<Element>(item));
                }

                return StatusCode::code(Status::Ok);
            } catch (const std::bad_alloc&) {
                return StatusCode::code(Status::ResourceExhausted);
            } catch (...) {
                return StatusCode::code(Status::InvalidDescriptor);
            }
        };
        const auto status = StatusCode::from(polyglue_list_read(owner, kind<Element>(), read, &result));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return result;
    }

   private:
    template <typename Storage, typename Element, auto Decode>
    static std::vector<Element> materializeNominal(polyglue_array_view view) {
        const auto* input = static_cast<const Storage*>(view.data);
        std::vector<Element> output;
        output.reserve(static_cast<std::size_t>(view.count));

        for (std::uint64_t index = 0; index < view.count; ++index) {
            output.push_back(Decode(input[index]));
        }

        return output;
    }

    void reserve(std::size_t count, std::size_t width) {
        if (count > POLYGLUE_DEFAULT_MAX_VALUE_BYTES / width || count > (POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES - storedBytes) / width) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        storedBytes += count * width;
    }

    template <typename Element>
    static constexpr bool supported = std::is_same_v<Element, std::string> || std::is_same_v<Element, std::vector<std::uint8_t>>;

    template <typename Element>
    static consteval polyglue_list_kind kind() {
        static_assert(supported<Element>);
        return std::is_same_v<Element, std::string> ? POLYGLUE_LIST_UTF8 : POLYGLUE_LIST_BYTES;
    }

    template <typename Element>
    static Element element(polyglue_bytes_view item) {
        if constexpr (std::is_same_v<Element, std::string>) {
            return Value::text(item);
        } else {
            return Value::bytes(item);
        }
    }

    std::vector<std::vector<polyglue_bytes_view>> buffers;
    std::vector<std::vector<std::uint8_t>> booleanBuffers;
    std::vector<std::unique_ptr<void, decltype(&std::free)>> nominalBuffers;
    std::uint64_t storedBytes{};
};

}  // namespace polyglue::detail

#endif
