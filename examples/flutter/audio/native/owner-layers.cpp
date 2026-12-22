#include <polyglue/abi.h>
#include <polyglue/service.h>

#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status.hpp>

#include "cpp-playback-owner.hpp"
#include "owner-providers.h"

namespace playback::flutter {

// Sets the C++ layer in the shared playback owner slot and reports the C ABI status, because Dart calls it through FFI.
class OwnerLayers {
   public:
    static polyglue::Status setCpp() noexcept {
        try {
            polyglue::ServiceRegistry::set<::playback::PlaybackOwner>(std::make_shared<CppPlaybackOwner>());
            return polyglue::Status::Ok;
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        } catch (...) {
            return polyglue::Status::ProviderFailed;
        }
    }

    // Reads the live providers of the process runtime, so the test can prove that every layer returns to its baseline.
    static flutter_owner_providers providers() noexcept {
        polyglue::abi::Token context{};
        const auto opened = polyglue_runtime_context(&context, nullptr);

        if (opened != polyglue::Status::Ok) {
            return {opened, 0};
        }

        polyglue::abi::ContextCounts counts{};
        counts.header = {polyglue::abi::abiVersion, sizeof(counts)};
        const auto read = polyglue_context_counts_read(context, &counts, nullptr);
        return {read, counts.providers};
    }
};

}  // namespace playback::flutter

extern "C" __attribute__((visibility("default"))) polyglue_status POLYGLUE_CALL flutter_owner_set_cpp(void) {
    return playback::flutter::OwnerLayers::setCpp();
}

extern "C" __attribute__((visibility("default"))) flutter_owner_providers POLYGLUE_CALL flutter_owner_read_providers(void) {
    return playback::flutter::OwnerLayers::providers();
}
