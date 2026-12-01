#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <polyglue/dart-provider.hpp>
#include <vector>

#include "array-provider.h"
#include "list-provider.h"
#include "polyglue-native.hpp"

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind_arrays(const polyglue_token* context, polyglue_token* owner) {
    return polyglue_fixture_array_bind_cpp(*context, owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind_lists(const polyglue_token* context, polyglue_token* owner) {
    try {
        std::unique_ptr<arrays::ListStore::Provider> provider = std::make_unique<ListProvider>();
        return arrays::ListStore::bind(*context, provider, owner);
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify_arrays(dart::Attachment* attachment, const polyglue_token* owner) {
    try {
        const dart::Entry entry(attachment);
        const auto store = arrays::SyncStore::connect(*owner);
        const auto packet = store->echo(arrays::Packet{"x"});
        const std::vector<std::uint64_t> values{std::numeric_limits<std::uint64_t>::max(), UINT64_C(9007199254740993)};
        const auto success = store->inspect(std::vector<float>{1.5f});
        const auto failure = store->inspect(std::nullopt);
        const auto defaults = store->defaults(arrays::ArrayDefaults{});
        const std::vector<std::vector<std::uint8_t>> blobs{{0, 255}, {}, {0, 255}};
        auto input = arrays::ListPacket{};
        input.blobs = blobs;
        const auto lists = store->lists(input);

        if (lists.blobs != blobs || lists.names != input.names || lists.selected != input.selected || lists.exact != values || lists.narrow != input.narrow || store->numbers({0, 255, 0}) != input.narrow) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        try {
            store->numbers({7});
            return POLYGLUE_INVALID_DESCRIPTOR;
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::InvalidDescriptor) {
                return polyglue::StatusCode::code(error.status());
            }
        }

        const bool matches = packet.label == "x" && packet.enabled == polyglue::BoolArray{true, false} && !packet.samples && store->wide(values) == values &&
                             success.isSuccess() && success.value() == std::vector<float>{1.5f} && !failure.isSuccess() && failure.error() == polyglue::BoolArray{true, false} &&
                             defaults.signedValues == std::vector<std::int64_t>{INT64_MIN, INT64_MAX} && defaults.unsignedValues == std::vector<std::uint64_t>{UINT64_MAX};
        return matches ? POLYGLUE_OK : POLYGLUE_INVALID_DESCRIPTOR;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}
