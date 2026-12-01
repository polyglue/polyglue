#include "values-interop.h"

#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <vector>

#include "polyglue-native.hpp"

namespace messages::interop {

class StoreProvider final : public messages::Store {
   public:
    messages::Packet echo(messages::Packet input) override {
        return input;
    }

    std::string text(std::string input) override {
        if (input == "bad result") {
            return std::string(1, static_cast<char>(0xff));
        }

        return input;
    }

    std::vector<std::uint8_t> binary(std::vector<std::uint8_t> input) override {
        return input;
    }

    std::uint64_t length(std::string input) override {
        return input.size();
    }
};

}  // namespace messages::interop

using messages::interop::StoreProvider;

extern "C" polyglue_status set_cpp_value_store_service(void) {
    try {
        polyglue::ServiceRegistry::set<messages::Store>(std::make_shared<StoreProvider>());
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    } catch (...) {
        return POLYGLUE_PROVIDER_FAILED;
    }
}

extern "C" polyglue_status verify_value_store_service(void) {
    try {
        const auto consumer = polyglue::ServiceRegistry::get<messages::Store>();
        const std::string text("\xef\xbb\xbf\x65\xcc\x81\x00\xf0\x9f\x92\xa1", 11);
        const std::vector<std::uint8_t> bytes{0xff, 0, 0x80};
        const auto response = consumer->echo({bytes, {text, true}});

        if (response.payload != bytes || response.header.text != text || !response.header.active || consumer->text(text) != text || consumer->binary(bytes) != bytes || consumer->length(text) != text.size()) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        if (!consumer->text({}).empty() || !consumer->binary({}).empty()) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        try {
            (void)consumer->text("provider error");
            return POLYGLUE_INVALID_DESCRIPTOR;
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::ProviderFailed ? POLYGLUE_OK : polyglue::StatusCode::code(error.status());
        }
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    } catch (...) {
        return POLYGLUE_PROVIDER_FAILED;
    }
}

extern "C" polyglue_status bind_cpp_value_store(polyglue_token context, polyglue_token* owner) {
    try {
        std::unique_ptr<messages::Store> provider = std::make_unique<StoreProvider>();
        return messages::Store::bind(context, provider, owner);
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    } catch (...) {
        return POLYGLUE_PROVIDER_FAILED;
    }
}

extern "C" polyglue_status verify_foreign_value_store(polyglue_token owner) {
    try {
        const auto consumer = messages::Store::connect(owner);
        const std::string text("\xef\xbb\xbf\x65\xcc\x81\x00\xf0\x9f\x92\xa1", 11);
        const std::vector<std::uint8_t> bytes{0xff, 0, 0x80};
        const auto response = consumer->echo({bytes, {text, true}});

        if (response.payload != bytes || response.header.text != text || !response.header.active || consumer->text(text) != text || consumer->binary(bytes) != bytes || consumer->length(text) != text.size()) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        if (!consumer->text({}).empty() || !consumer->binary({}).empty()) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        try {
            (void)consumer->text("provider error");
            return POLYGLUE_INVALID_DESCRIPTOR;
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::ProviderFailed ? POLYGLUE_OK : polyglue::StatusCode::code(error.status());
        }
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    } catch (...) {
        return POLYGLUE_PROVIDER_FAILED;
    }
}
