#ifndef APP_ADVANCED_COUNT_PUMP_HPP
#define APP_ADVANCED_COUNT_PUMP_HPP

#include <cstdint>
#include <polyglue/stream-abi.hpp>
#include <utility>

#include "polyglue-native.hpp"

namespace app::advanced::fixture {

using Int64Stream = decltype(std::declval<Keeper&>().count(0));

// Produces 1 to limit without a thread: each producer watch offers until the stream has no room, then waits for the next demand. The pump deletes itself when the stream ends or its subscriber cancels.
class CountPump {
   public:
    static Int64Stream start(int64_t limit) {
        polyglue_token context{};
        polyglue_token producer{};
        polyglue_token source{};

        if (polyglue_runtime_context(&context) != POLYGLUE_OK || polyglue_stream_create(context, 4, &producer, &source) != POLYGLUE_OK) {
            throw polyglue::RuntimeError(polyglue::Status::ResourceExhausted);
        }

        auto* pump = new CountPump(producer, limit);
        pump->arm();
        return polyglue::detail::StreamAbi::adopt<Int64Stream>(&source);
    }

   private:
    CountPump(polyglue_token producer, int64_t limit) noexcept : storedProducer(producer), storedLimit(limit) {}

    static void POLYGLUE_CALL ready(void* data) noexcept {
        static_cast<CountPump*>(data)->offer();
    }

    static void POLYGLUE_CALL keep(void*) noexcept {}

    void arm() noexcept {
        polyglue_notification notification{this, CountPump::ready, CountPump::keep};

        if (polyglue_stream_producer_watch(storedProducer, &notification) != POLYGLUE_OK) {
            finish(false);
        }
    }

    void offer() noexcept {
        while (storedNext <= storedLimit) {
            const auto status = polyglue_advanced_stream_int64_offer(storedProducer, storedNext);

            if (status == POLYGLUE_NOT_READY) {
                arm();
                return;
            }

            if (status != POLYGLUE_OK) {
                finish(false);
                return;
            }

            ++storedNext;
        }

        finish(true);
    }

    void finish(bool ended) noexcept {
        if (ended) {
            (void)polyglue_stream_end(storedProducer, POLYGLUE_OK);
        }

        (void)polyglue_stream_release(storedProducer);
        delete this;
    }

    polyglue_token storedProducer;
    int64_t storedLimit;
    int64_t storedNext = 1;
};

}  // namespace app::advanced::fixture

#endif
