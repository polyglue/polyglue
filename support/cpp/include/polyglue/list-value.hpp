#ifndef POLYGLUE_CPP_LIST_VALUE_HPP
#define POLYGLUE_CPP_LIST_VALUE_HPP

#include <polyglue/array.h>
#include <polyglue/list-capture.h>
#include <polyglue/value-capture.h>

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <polyglue/runtime-call.hpp>
#include <polyglue/status.hpp>
#include <polyglue/value.hpp>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue::detail {

class ListValue {
   public:
    template <typename Element>
    abi::ListView view(const std::vector<Element>& values) {
        static_assert(supported<Element>);

        if (values.empty()) {
            return {};
        }

        reserve(values.size(), sizeof(abi::BytesView));
        auto& descriptors = buffers.emplace_back();
        descriptors.reserve(values.size());

        for (const auto& element : values) {
            descriptors.push_back(Value::view(element));
        }

        return {descriptors.data(), descriptors.size()};
    }

    abi::ArrayView view(const std::vector<bool>& values) {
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

    // Holds the representation an adapter made for an external type, whose storage the C value borrows.
    template <typename Representation>
    const Representation& keep(Representation representation) {
        auto stored = std::make_shared<const Representation>(std::move(representation));
        const auto& result = *stored;
        representations.push_back(std::move(stored));
        return result;
    }

    // Encodes any sized range, such as a vector, a set or a map, into one owned element array.
    template <typename Storage, typename Values, typename Encode>
    abi::ArrayView viewNominal(const Values& values, Encode encode) {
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
    static std::vector<Element> copyNominal(abi::ArrayView view, abi::ScalarKind kind) {
        RuntimeCall runtime;
        runtime.require(polyglue_array_validate(kind, view, runtime.details()));

        return materializeNominal<Storage, Element, Decode>(view);
    }

    template <typename Storage, typename Element, auto Decode>
    static std::vector<Element> copyNominal(abi::Token owner, abi::ScalarKind kind) {
        std::vector<Element> result;
        const auto reader = [](void* cookie, abi::ArrayView view) noexcept -> abi::Status {
            try {
                *static_cast<std::vector<Element>*>(cookie) = materializeNominal<Storage, Element, Decode>(view);
                return Status::Ok;
            } catch (const RuntimeError& error) {
                return error.status();
            } catch (const std::bad_alloc&) {
                return Status::ResourceExhausted;
            } catch (...) {
                return Status::InternalError;
            }
        };
        RuntimeCall runtime;
        runtime.require(polyglue_array_read(owner, kind, reader, &result, runtime.details()));

        return result;
    }

    template <typename Element>
    static std::vector<Element> copy(abi::ListView view) {
        RuntimeCall runtime;
        runtime.require(polyglue_list_validate(kind<Element>(), view, runtime.details()));

        std::vector<Element> result;
        result.reserve(static_cast<std::size_t>(view.count));

        for (std::uint64_t index = 0; index < view.count; ++index) {
            result.push_back(element<Element>(view.elements[index]));
        }

        return result;
    }

    template <typename Element>
    static std::vector<Element> copy(abi::Token owner) {
        std::vector<Element> result;
        const auto read = [](void* cookie, const abi::ListAccess* access) noexcept -> abi::Status {
            try {
                auto& output = *static_cast<std::vector<Element>*>(cookie);
                const auto count = polyglue_list_count(access);
                output.reserve(static_cast<std::size_t>(count));

                for (std::uint64_t index = 0; index < count; ++index) {
                    abi::BytesView item{};
                    const auto status = static_cast<Status>(polyglue_list_get(access, index, &item, nullptr));

                    if (status != Status::Ok) {
                        return status;
                    }

                    output.push_back(element<Element>(item));
                }

                return Status::Ok;
            } catch (const std::bad_alloc&) {
                return Status::ResourceExhausted;
            } catch (...) {
                return Status::InvalidDescriptor;
            }
        };
        RuntimeCall runtime;
        runtime.require(polyglue_list_read(owner, kind<Element>(), read, &result, runtime.details()));

        return result;
    }

   private:
    template <typename Storage, typename Element, auto Decode>
    static std::vector<Element> materializeNominal(abi::ArrayView view) {
        const auto* input = static_cast<const Storage*>(view.data);
        std::vector<Element> output;
        output.reserve(static_cast<std::size_t>(view.count));

        for (std::uint64_t index = 0; index < view.count; ++index) {
            output.push_back(Decode(input[index]));
        }

        return output;
    }

    void reserve(std::size_t count, std::size_t width) {
        if (count > abi::defaultMaxValueBytes / width || count > (abi::defaultMaxConversionBytes - storedBytes) / width) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        storedBytes += count * width;
    }

    template <typename Element>
    static constexpr bool supported = std::is_same_v<Element, std::string> || std::is_same_v<Element, std::vector<std::uint8_t>>;

    template <typename Element>
    static consteval abi::ListKind kind() {
        static_assert(supported<Element>);
        return std::is_same_v<Element, std::string> ? abi::listUtf8 : abi::listBytes;
    }

    template <typename Element>
    static Element element(abi::BytesView item) {
        if constexpr (std::is_same_v<Element, std::string>) {
            return Value::text(item);
        } else {
            return Value::bytes(item);
        }
    }

    std::vector<std::vector<abi::BytesView>> buffers;
    std::vector<std::vector<std::uint8_t>> booleanBuffers;
    std::vector<std::unique_ptr<void, decltype(&std::free)>> nominalBuffers;
    std::vector<std::shared_ptr<const void>> representations;
    std::uint64_t storedBytes{};
};

}  // namespace polyglue::detail

#endif
