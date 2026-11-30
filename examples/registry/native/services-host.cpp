#include "services-host.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>

#include "cpp-translator.hpp"
#include "polyglue-native.hpp"
#include "services-host.h"

namespace services::example {

ServicesHost& ServicesHost::instance() {
    static ServicesHost host;
    return host;
}

polyglue_status ServicesHost::start() {
    const auto opened = polyglue_context_open(&context);

    if (opened != POLYGLUE_OK) {
        return opened;
    }

    try {
        selection.emplace(polyglue::DefaultContext::select(context));
        auto registry = polyglue::ServiceRegistry::global();
        translator.emplace(registry.registerService<Translator>(std::make_shared<CppTranslator>()));
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    }
}

polyglue_status ServicesHost::playMedia(const std::string& url) {
    try {
        const auto player = polyglue::ServiceRegistry::global().get<MediaPlayer>();
        player->play(url).get();
        player->pause().get();
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    }
}

polyglue_status ServicesHost::stop() {
    translator.reset();
    selection.reset();
    const auto closed = polyglue_context_close(context);

    if (closed != POLYGLUE_OK && closed != POLYGLUE_DRAIN_PENDING) {
        return closed;
    }

    const auto drained = polyglue_context_await_closed(context, 5000);

    if (drained != POLYGLUE_OK) {
        return drained;
    }

    return polyglue_context_release(context);
}

}  // namespace services::example

extern "C" polyglue_status services_start(void) {
    return services::example::ServicesHost::instance().start();
}

extern "C" polyglue_status services_play_media(const char* url) {
    if (url == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return services::example::ServicesHost::instance().playMedia(url);
}

extern "C" polyglue_status services_stop(void) {
    return services::example::ServicesHost::instance().stop();
}
