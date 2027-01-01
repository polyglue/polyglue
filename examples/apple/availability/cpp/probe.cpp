#include <optics/Camera.hpp>
#include <optics/Frame.hpp>
#include <optics/Probe.hpp>
#include <polyglue/runtime-error.hpp>

namespace app::availability {

// C++ reaches the Swift camera through its proxy: the method every system has runs, and the one that needs a newer system fails before Swift runs.
int32_t Probe::check(::std::shared_ptr<Camera> camera) {
    if (camera->size() != 3) {
        return 0;
    }

    try {
        camera->capture(Frame{1});
    } catch (const ::polyglue::RuntimeError& error) {
        return error.status() == ::polyglue::Status::UnavailablePlatform ? 1 : 0;
    }

    return 0;
}

}  // namespace app::availability
