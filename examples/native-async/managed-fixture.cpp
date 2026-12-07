#include "managed-fixture.h"

#include <cstdlib>
#include <limits>
#include <mutex>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-code.hpp>
#include <polyglue/status-guard.hpp>

#include "async-example.hpp"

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
            Statuses::requireOk(completion.fail(polyglue::Status::ProviderFailed, "The message was rejected"));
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

// The exported entry points as C++ code, so each export only converts the returned status at the C boundary.
class Exports {
   public:
    static polyglue::Status asyncFixtureSetSensor() {
        polyglue::ServiceRegistry::set<example::Sensor>(std::make_shared<Sensor>());
        return polyglue::Status::Ok;
    }

    static polyglue::Status asyncFixtureSetMessages() {
        polyglue::ServiceRegistry::set<example::Messages>(std::make_shared<Messages>());
        return polyglue::Status::Ok;
    }
};

}  // namespace app::async_example::fixture

using app::async_example::fixture::Echo;
using app::async_example::fixture::Messages;
using app::async_example::fixture::mutex;
using app::async_example::fixture::pending;
using app::async_example::fixture::Sensor;

namespace example = app::async_example;

extern "C" polyglue_status polyglue_async_fixture_set_sensor(void) {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(app::async_example::fixture::Exports::asyncFixtureSetSensor));
}

extern "C" polyglue_status polyglue_async_fixture_set_messages(void) {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(app::async_example::fixture::Exports::asyncFixtureSetMessages));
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
            return polyglue::StatusCode::code(polyglue::Status::InvalidState);
        }

        finished.emplace(std::move(*pending));
        pending.reset();
    }

    return polyglue::StatusCode::code(finished->completion.complete(finished->input));
}
