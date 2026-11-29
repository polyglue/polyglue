#include "managed-fixture.h"

#include <cstdlib>
#include <limits>
#include <mutex>
#include <optional>

#include "polyglue-native.hpp"

namespace {

namespace pg = app::async_example;

struct Echo {
    pg::Message input;
    polyglue::Completion<pg::Message> completion;
};

std::mutex mutex;
std::optional<Echo> pending;

void require_ok(pg_status status) {
    if (status != PG_OK) {
        std::abort();
    }
}

class Messages final : public pg::Messages::Provider {
   public:
    void echo(pg::Message input, polyglue::Completion<pg::Message> completion) override {
        const std::lock_guard lock(mutex);

        if (pending) {
            std::abort();
        }

        pending.emplace(Echo{std::move(input), std::move(completion)});
    }

    void text(std::string input, polyglue::Completion<std::string> completion) override {
        if (input == "reject") {
            require_ok(completion.fail(PG_PROVIDER_FAILED));
            return;
        }

        require_ok(completion.complete(input));
    }
};

class Sensor final : public pg::Sensor::Provider {
   public:
    void calibrate(pg::Reading reading, std::int16_t offset, polyglue::Completion<pg::Reading> completion) override {
        const auto adjusted = static_cast<std::int64_t>(reading.value) + offset;

        if (adjusted < std::numeric_limits<std::int32_t>::min() || adjusted > std::numeric_limits<std::int32_t>::max()) {
            require_ok(completion.fail(PG_INVALID_ARGUMENT));
            return;
        }

        reading.value = static_cast<std::int32_t>(adjusted);
        require_ok(completion.complete(reading));
    }

    void reset(polyglue::Completion<void> completion) override {
        require_ok(completion.complete());
    }

    std::uint32_t count() override { return 7; }
};

}  // namespace

extern "C" pg_status pg_async_fixture_bind_sensor(pg_token context, pg_token* owner) {
    std::unique_ptr<pg::Sensor::Provider> sensor = std::make_unique<Sensor>();
    return pg::Sensor::bind(context, sensor, owner);
}

extern "C" pg_status pg_async_fixture_bind_messages(pg_token context, pg_token* owner) {
    std::unique_ptr<pg::Messages::Provider> messages = std::make_unique<Messages>();
    return pg::Messages::bind(context, messages, owner);
}

extern "C" std::uint8_t pg_async_fixture_echo_pending() {
    const std::lock_guard lock(mutex);
    return pending.has_value();
}

extern "C" pg_status pg_async_fixture_finish_echo() {
    std::optional<Echo> finished;

    {
        const std::lock_guard lock(mutex);

        if (!pending) {
            return PG_INVALID_STATE;
        }

        finished.emplace(std::move(*pending));
        pending.reset();
    }

    return finished->completion.complete(finished->input);
}
