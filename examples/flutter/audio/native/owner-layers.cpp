#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-code.hpp>

#include "cpp-playback-owner.hpp"

namespace playback::flutter {

// Sets the C++ layer in the shared playback owner slot and reports the C ABI status, because Dart calls it through FFI.
class OwnerLayers {
   public:
    static polyglue_status setCpp() noexcept {
        try {
            polyglue::ServiceRegistry::set<::playback::PlaybackOwner>(std::make_shared<CppPlaybackOwner>());
            return POLYGLUE_OK;
        } catch (const polyglue::RuntimeError& error) {
            return polyglue::StatusCode::code(error.status());
        } catch (...) {
            return POLYGLUE_PROVIDER_FAILED;
        }
    }
};

}  // namespace playback::flutter

extern "C" __attribute__((visibility("default"))) polyglue_status POLYGLUE_CALL flutter_owner_set_cpp(void) {
    return playback::flutter::OwnerLayers::setCpp();
}
