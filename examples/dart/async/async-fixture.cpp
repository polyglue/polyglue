#include <cstdlib>
#include <optional>
#include <thread>
#include <utility>

#include <polyglue/dart-attachment.hpp>

#include "polyglue-native.hpp"

namespace pg = app::async_example;

namespace {

class Messages final : public pg::Messages::Provider {
   public:
    void echo(pg::Message input, polyglue::Completion<pg::Message> completion) override {
        input_ = std::move(input);
        completion_.emplace(std::move(completion));
    }

    void text(std::string input, polyglue::Completion<std::string> completion) override {
        if (input == "reject") {
            const auto status = completion.fail(PG_PROVIDER_FAILED);

            if (status != PG_OK) {
                std::abort();
            }

            return;
        }

        if (completion.complete(input) != PG_OK) {
            std::abort();
        }
    }

    pg_status finish() {
        if (!completion_) {
            return PG_INVALID_STATE;
        }

        pg_status result = PG_INTERNAL_ERROR;

        {
            const std::jthread worker([input = std::move(input_), completion = std::move(*completion_), &result]() mutable {
                result = completion.complete(input);
            });
        }

        completion_.reset();
        return result;
    }

   private:
    pg::Message input_{};
    std::optional<polyglue::Completion<pg::Message>> completion_;
};

class Sensor final : public pg::Sensor::Provider {
   public:
    void calibrate(pg::Reading reading, std::int16_t offset, polyglue::Completion<pg::Reading> completion) override {
        reading.value += offset;

        if (completion.complete(reading) != PG_OK) {
            std::abort();
        }
    }

    void reset(polyglue::Completion<void> completion) override {
        if (completion.complete() != PG_OK) {
            std::abort();
        }
    }

    std::uint32_t count() override {
        return 1;
    }
};

Messages* provider = nullptr;

}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_bind(const pg_token* context, pg_token* owner) {
    auto messages = std::make_unique<Messages>();
    auto* pointer = messages.get();
    std::unique_ptr<pg::Messages::Provider> implementation = std::move(messages);
    const auto status = pg::Messages::bind(*context, implementation, owner);

    if (status == PG_OK) {
        provider = pointer;
    }

    return status;
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_finish() {
    return provider->finish();
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_bind_sensor(const pg_token* context, pg_token* owner) {
    std::unique_ptr<pg::Sensor::Provider> sensor = std::make_unique<Sensor>();
    return pg::Sensor::bind(*context, sensor, owner);
}
