#include "managed-fixture.h"

#include <cstdlib>
#include <limits>
#include <mutex>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>

#include "polyglue-native.hpp"

namespace app::async_example::fixture {

namespace example = app::async_example;

struct Echo {
    example::Message input;
    polyglue::Completion<example::Message> completion;
};

std::mutex mutex;
std::optional<Echo> pending;

class Statuses {
   public:
    static void requireOk(polyglue::Status status) {
        if (status != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

class Messages final : public example::Messages::Provider {
   public:
    void echo(example::Message input, polyglue::Completion<example::Message> completion) override {
        const std::lock_guard lock(mutex);

        if (pending) {
            std::abort();
        }

        pending.emplace(Echo{std::move(input), std::move(completion)});
    }

    void text(std::string input, polyglue::Completion<std::string> completion) override {
        if (input == "reject") {
            Statuses::requireOk(completion.fail(polyglue::Status::ProviderFailed));
            return;
        }

        Statuses::requireOk(completion.complete(input));
    }
};

class Sensor final : public example::Sensor::Provider {
   public:
    void calibrate(example::Reading reading, std::int16_t offset, polyglue::Completion<example::Reading> completion) override {
        const auto adjusted = static_cast<std::int64_t>(reading.value) + offset;

        if (adjusted < std::numeric_limits<std::int32_t>::min() || adjusted > std::numeric_limits<std::int32_t>::max()) {
            Statuses::requireOk(completion.fail(polyglue::Status::InvalidArgument));
            return;
        }

        reading.value = static_cast<std::int32_t>(adjusted);
        Statuses::requireOk(completion.complete(reading));
    }

    void reset(polyglue::Completion<void> completion) override {
        Statuses::requireOk(completion.complete());
    }

    std::uint32_t count() override { return 7; }
};

}  // namespace app::async_example::fixture

using app::async_example::fixture::Echo;
using app::async_example::fixture::Messages;
using app::async_example::fixture::Sensor;
using app::async_example::fixture::mutex;
using app::async_example::fixture::pending;

namespace example = app::async_example;

extern "C" polyglue_status polyglue_async_fixture_bind_sensor(polyglue_token context, polyglue_token* owner) {
    std::unique_ptr<example::Sensor::Provider> sensor = std::make_unique<Sensor>();
    return example::Sensor::bind(context, sensor, owner);
}

extern "C" polyglue_status polyglue_async_fixture_bind_messages(polyglue_token context, polyglue_token* owner) {
    std::unique_ptr<example::Messages::Provider> messages = std::make_unique<Messages>();
    return example::Messages::bind(context, messages, owner);
}

extern "C" polyglue_status polyglue_async_fixture_set_sensor(void) {
    try {
        polyglue::ServiceRegistry::set<example::Sensor>(std::make_shared<Sensor>());
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

extern "C" polyglue_status polyglue_async_fixture_set_messages(void) {
    try {
        polyglue::ServiceRegistry::set<example::Messages>(std::make_shared<Messages>());
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

extern "C" std::uint8_t polyglue_async_fixture_echo_pending() {
    const std::lock_guard lock(mutex);
    return pending.has_value();
}

extern "C" polyglue_status polyglue_async_fixture_finish_echo() {
    std::optional<Echo> finished;

    {
        const std::lock_guard lock(mutex);

        if (!pending) {
            return POLYGLUE_INVALID_STATE;
        }

        finished.emplace(std::move(*pending));
        pending.reset();
    }

    return polyglue::StatusCode::code(finished->completion.complete(finished->input));
}
