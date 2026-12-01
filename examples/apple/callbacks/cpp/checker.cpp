#include <cstdint>
#include <memory>
#include <string>

#include "polyglue-native.hpp"

namespace app::callbacks::example {

// Drives a Swift uploader with C++ lambdas and reports the first broken expectation.
class UploaderChecks {
   public:
    static std::string run(const std::shared_ptr<app::callbacks::Uploader>& uploader) {
        auto calls = std::make_shared<int64_t>(0);
        const auto sent = uploader->send(5, [calls](int64_t done, int64_t total) { return ++*calls < 3 && done <= total; });

        if (sent != 2 || *calls != 3) {
            return "scoped progress stopped at " + std::to_string(sent);
        }

        uploader->keep([calls](int64_t done, int64_t) { return ++*calls > 3 && done == 7; });

        if (!uploader->fire(7)) {
            return "retained progress was not kept";
        }

        const auto named = uploader->name([](std::string value) { return value + "!"; }, "go");

        if (named != "go!") {
            return "one-shot label returned " + named;
        }

        return "ok";
    }
};

}  // namespace app::callbacks::example

std::string app::callbacks::Checker::verify(std::shared_ptr<app::callbacks::Uploader> uploader) {
    return app::callbacks::example::UploaderChecks::run(uploader);
}
