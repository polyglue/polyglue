#include <async-example/Message.hpp>
#include <async-example/Messages.hpp>
#include <async-example/Reading.hpp>
#include <async-example/Sensor.hpp>
#include <cstdlib>
#include <memory>
#include <optional>
#include <polyglue/dart/attachment.hpp>
#include <polyglue/service-registry.hpp>
#include <thread>
#include <utility>

namespace example = app::async_example;

namespace app::async_example::fixture {

class Messages final : public example::Messages {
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

    polyglue::Status finish() {
        if (!storedCompletion) {
            return polyglue::Status::InvalidState;
        }

        polyglue::Status result = polyglue::Status::InternalError;

        {
            const std::jthread worker([input = std::move(storedInput), completion = std::move(*storedCompletion), &result]() mutable {
                result = completion.complete(input);
            });
        }

        storedCompletion.reset();
        return result;
    }

   private:
    example::Message storedInput{};
    std::optional<polyglue::Completion<example::Message>> storedCompletion;
};

class Sensor final : public example::Sensor {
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
    static polyglue::Status setMessages() {
        try {
            auto messages = std::make_shared<Messages>();
            polyglue::ServiceRegistry::set<example::Messages>(messages);
            provider = messages.get();
            return polyglue::Status::Ok;
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        } catch (...) {
            return polyglue::Status::InternalError;
        }
    }

    static polyglue::Status setSensor() {
        try {
            polyglue::ServiceRegistry::set<example::Sensor>(std::make_shared<Sensor>());
            return polyglue::Status::Ok;
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        } catch (...) {
            return polyglue::Status::InternalError;
        }
    }
};

}  // namespace app::async_example::fixture

using app::async_example::fixture::provider;
using app::async_example::fixture::Services;

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_fixture_set_messages() {
    return Services::setMessages();
}

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_fixture_finish() {
    return provider->finish();
}

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_fixture_set_sensor() {
    return Services::setSensor();
}
