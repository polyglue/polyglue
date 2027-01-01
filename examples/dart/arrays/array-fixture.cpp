#include <arrays/ArrayDefaults.hpp>
#include <arrays/ListRecording.hpp>
#include <arrays/ListStore.hpp>
#include <arrays/Recording.hpp>
#include <arrays/SyncStore.hpp>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <polyglue/dart/entry.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-guard.hpp>
#include <polyglue/status.hpp>
#include <vector>

#include "array-provider.h"
#include "list-provider.h"

namespace dart = polyglue::dart;

namespace fixture {

// The exported entry points as C++ code, so each export only converts the returned status at the C boundary.
class Exports {
   public:
    static polyglue::Status fixtureSetLists() {
        polyglue::ServiceRegistry::set<arrays::ListStore>(std::make_shared<ListProvider>());
        return polyglue::Status::Ok;
    }

    static polyglue::Status fixtureVerifyArrays(dart::Attachment* attachment) {
        const dart::Entry entry(attachment);
        const auto store = polyglue::ServiceRegistry::get<arrays::SyncStore>();
        const auto recording = store->echo(arrays::Recording{"x"});
        const std::vector<std::uint64_t> values{std::numeric_limits<std::uint64_t>::max(), UINT64_C(9007199254740993)};
        const auto success = store->inspect(std::vector<float>{1.5f});
        const auto failure = store->inspect(std::nullopt);
        const auto defaults = store->defaults(arrays::ArrayDefaults{});
        const std::vector<std::vector<std::uint8_t>> blobs{{0, 255}, {}, {0, 255}};
        auto input = arrays::ListRecording{};
        input.blobs = blobs;
        const auto lists = store->lists(input);

        if (lists.blobs != blobs || lists.names != input.names || lists.selected != input.selected || lists.exact != values || lists.narrow != input.narrow || store->numbers({0, 255, 0}) != input.narrow) {
            return polyglue::Status::InvalidDescriptor;
        }

        try {
            store->numbers({7});
            return polyglue::Status::InvalidDescriptor;
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::InvalidDescriptor) {
                return error.status();
            }
        }

        const bool matches = recording.label == "x" && recording.enabled == std::vector<bool>{true, false} && !recording.samples && store->wide(values) == values &&
                             success.isSuccess() && success.value() == std::vector<float>{1.5f} && !failure.isSuccess() && failure.error() == std::vector<bool>{true, false} &&
                             defaults.signedValues == std::vector<std::int64_t>{INT64_MIN, INT64_MAX} && defaults.unsignedValues == std::vector<std::uint64_t>{UINT64_MAX};
        return matches ? polyglue::Status::Ok : polyglue::Status::InvalidDescriptor;
    }
};

}  // namespace fixture

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_fixture_set_arrays() {
    return array_provider_set_service();
}

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_fixture_set_lists() {
    return polyglue::StatusGuard::run(fixture::Exports::fixtureSetLists);
}

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_fixture_verify_arrays(dart::Attachment* attachment) {
    // clang-format off
    return polyglue::StatusGuard::run([&] { return fixture::Exports::fixtureVerifyArrays(attachment); });
    // clang-format on
}
