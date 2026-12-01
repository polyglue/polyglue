#include "services-core.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>

#include "cpp-translator.hpp"
#include "polyglue-native.hpp"
#include "services-core.h"

namespace services::example {

polyglue_status ServicesCore::start() {
    try {
        polyglue::ServiceRegistry::set<Translator>(std::make_shared<CppTranslator>());
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

polyglue_status ServicesCore::playMedia(const std::string& url) {
    try {
        const auto player = polyglue::ServiceRegistry::get<MediaPlayer>();
        player->play(url).get();
        player->pause().get();
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

}  // namespace services::example

extern "C" polyglue_status services_start(void) {
    return services::example::ServicesCore::start();
}

extern "C" polyglue_status services_play_media(const char* url) {
    if (url == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return services::example::ServicesCore::playMedia(url);
}
