#include "services-core.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>
#include <services/MediaPlayer.hpp>
#include <services/Translator.hpp>

#include "cpp-translator.hpp"
#include "services-core.h"

namespace services::example {

polyglue::Status ServicesCore::start() {
    try {
        polyglue::ServiceRegistry::set<Translator>(std::make_shared<CppTranslator>());
        return polyglue::Status::Ok;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    }
}

polyglue::Status ServicesCore::playMedia(const std::string& url) {
    try {
        const auto player = polyglue::ServiceRegistry::get<MediaPlayer>();
        player->play(url).get();
        player->pause().get();
        return polyglue::Status::Ok;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    }
}

}  // namespace services::example

extern "C" polyglue_status services_start(void) {
    return services::example::ServicesCore::start();
}

extern "C" polyglue_status services_play_media(const char* url) {
    if (url == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    return services::example::ServicesCore::playMedia(url);
}
