#include <cstdlib>
#include <memory>
#include <optional>
#include <thread>
#include <utility>

#include <polyglue/dart-attachment.hpp>
#include <polyglue/service-registry.hpp>

#include "async-example.hpp"

namespace example = app::async_example;

namespace app::async_example::fixture {

class Messages final : public example::Messages::Provider {
   public:
    void echo(example::Message input, polyglue::Completion<example::Message> completion) override {
        storedInput = std::move(input);
        storedCompletion.emplace(std::move(completion));
    }

    void text(std::string input, polyglue::Completion<std::string> completion) override {
        if (input == "reject") {
            const auto status = completion.fail(polyglue::Status::ProviderFailed, "The message was rejected");

            if (status != polyglue::Status::Ok) {
                std::abort();
            }

            return;
        }

        if (completion.complete(input) != polyglue::Status::Ok) {
            std::abort();
        }
    }

    polyglue_status finish() {
        if (!storedCompletion) {
            return POLYGLUE_INVALID_STATE;
        }

        polyglue_status result = POLYGLUE_INTERNAL_ERROR;

        {
            const std::jthread worker([input = std::move(storedInput), completion = std::move(*storedCompletion), &result]() mutable {
                result = polyglue::StatusCode::code(completion.complete(input));
            });
        }

        storedCompletion.reset();
        return result;
    }

   private:
    example::Message storedInput{};
    std::optional<polyglue::Completion<example::Message>> storedCompletion;
};

class Sensor final : public example::Sensor::Provider {
   public:
    void calibrate(example::Reading reading, std::int16_t offset, polyglue::Completion<example::Reading> completion) override {
        reading.value += offset;

        if (completion.complete(reading) != polyglue::Status::Ok) {
            std::abort();
        }
    }

    void reset(polyglue::Completion<void> completion) override {
        if (completion.complete() != polyglue::Status::Ok) {
            std::abort();
        }
    }

    std::uint32_t count() override {
        return 1;
    }
};

Messages* provider = nullptr;

// Sets the C++ implementations as services and reports a failure as a status.
class Services {
   public:
    static polyglue_status setMessages() {
        try {
            auto messages = std::make_shared<Messages>();
            polyglue::ServiceRegistry::set<example::Messages>(messages);
            provider = messages.get();
            return POLYGLUE_OK;
        } catch (const polyglue::RuntimeError& error) {
            return polyglue::StatusCode::code(error.status());
        } catch (...) {
            return POLYGLUE_INTERNAL_ERROR;
        }
    }

    static polyglue_status setSensor() {
        try {
            polyglue::ServiceRegistry::set<example::Sensor>(std::make_shared<Sensor>());
            return POLYGLUE_OK;
        } catch (const polyglue::RuntimeError& error) {
            return polyglue::StatusCode::code(error.status());
        } catch (...) {
            return POLYGLUE_INTERNAL_ERROR;
        }
    }
};

}  // namespace app::async_example::fixture

using app::async_example::fixture::provider;
using app::async_example::fixture::Services;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_set_messages() {
    return Services::setMessages();
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_finish() {
    return provider->finish();
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_set_sensor() {
    return Services::setSensor();
}
