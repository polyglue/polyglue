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

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_bind_arrays(const pg_token* context, pg_token* owner) {
    return pg_fixture_array_bind_cpp(*context, owner);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_bind_lists(const pg_token* context, pg_token* owner) {
    try {
        std::unique_ptr<arrays::ListStore::Provider> provider = std::make_unique<ListProvider>();
        return arrays::ListStore::bind(*context, provider, owner);
    } catch (const std::bad_alloc&) {
        return PG_RESOURCE_EXHAUSTED;
    }
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_verify_arrays(dart::Attachment* attachment, const pg_token* owner) {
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
            return PG_INVALID_DESCRIPTOR;
        }

        try {
            store->numbers({7});
            return PG_INVALID_DESCRIPTOR;
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != PG_INVALID_DESCRIPTOR) {
                return error.status();
            }
        }

        const bool matches = packet.label == "x" && packet.enabled == polyglue::BoolArray{true, false} && !packet.samples && store->wide(values) == values &&
                             success.isSuccess() && success.value() == std::vector<float>{1.5f} && !failure.isSuccess() && failure.error() == polyglue::BoolArray{true, false} &&
                             defaults.signedValues == std::vector<std::int64_t>{INT64_MIN, INT64_MAX} && defaults.unsignedValues == std::vector<std::uint64_t>{UINT64_MAX};
        return matches ? PG_OK : PG_INVALID_DESCRIPTOR;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}
