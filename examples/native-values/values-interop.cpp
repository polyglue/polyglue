#include "values-interop.h"

#include <polyglue/service.h>

#include <cstdint>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-code.hpp>
#include <polyglue/status-guard.hpp>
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

// Sets and checks the value store service, each reporting its outcome as a status.
class StoreService {
   public:
    static polyglue::Status install() {
        // clang-format off
        return polyglue::StatusGuard::run([] {
            polyglue::ServiceRegistry::set<messages::Store>(std::make_shared<StoreProvider>());
        });
        // clang-format on
    }

    static polyglue::Status verify() {
        return polyglue::StatusGuard::run(StoreService::check);
    }

   private:
    static polyglue::Status check() {
        const auto consumer = polyglue::ServiceRegistry::get<messages::Store>();
        const std::string text("\xef\xbb\xbf\x65\xcc\x81\x00\xf0\x9f\x92\xa1", 11);
        const std::vector<std::uint8_t> bytes{0xff, 0, 0x80};
        const auto response = consumer->echo({bytes, {text, true}});

        if (response.payload != bytes || response.header.text != text || !response.header.active || consumer->text(text) != text || consumer->binary(bytes) != bytes || consumer->length(text) != text.size()) {
            return polyglue::Status::InvalidDescriptor;
        }

        if (!consumer->text({}).empty() || !consumer->binary({}).empty()) {
            return polyglue::Status::InvalidDescriptor;
        }

        try {
            (void)consumer->text("provider error");
            return polyglue::Status::InvalidDescriptor;
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::ProviderFailed ? polyglue::Status::Ok : error.status();
        }
    }
};

}  // namespace messages::interop

extern "C" polyglue_status set_cpp_value_store_service(void) {
    return polyglue::StatusCode::code(messages::interop::StoreService::install());
}

extern "C" polyglue_status verify_value_store_service(void) {
    return polyglue::StatusCode::code(messages::interop::StoreService::verify());
}

extern "C" polyglue_status get_value_store_service(polyglue_token* owner) {
    return owner == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_service_get(polyglue_messages_interface_store_service_key(), owner);
}
