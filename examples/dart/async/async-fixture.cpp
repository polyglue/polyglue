#include <cstdlib>
#include <optional>
#include <thread>
#include <utility>

#include <polyglue/dart-attachment.hpp>

#include "polyglue-native.hpp"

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
            const auto status = completion.fail(polyglue::Status::ProviderFailed);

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

}  // namespace app::async_example::fixture

using app::async_example::fixture::Messages;
using app::async_example::fixture::Sensor;
using app::async_example::fixture::provider;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind(const polyglue_token* context, polyglue_token* owner) {
    auto messages = std::make_unique<Messages>();
    auto* pointer = messages.get();
    std::unique_ptr<example::Messages::Provider> implementation = std::move(messages);
    const auto status = example::Messages::bind(*context, implementation, owner);

    if (status == POLYGLUE_OK) {
        provider = pointer;
    }

    return status;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_finish() {
    return provider->finish();
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind_sensor(const polyglue_token* context, polyglue_token* owner) {
    std::unique_ptr<example::Sensor::Provider> sensor = std::make_unique<Sensor>();
    return example::Sensor::bind(*context, sensor, owner);
}
