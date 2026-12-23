#include <polyglue/stream.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <polyglue/runtime-error.hpp>
#include <polyglue/stream-abi.hpp>
#include <polyglue/stream-source.hpp>
#include <polyglue/stream-subscription.hpp>
#include <semaphore>
#include <thread>

namespace polyglue::tests {

// The C++ reader of a stream, over items that carry no data.
class StreamReader {
   public:
    static void run() {
        keepsItsDemandWhenItSaturates();
        wakesWhenAnotherThreadCancels();
    }

   private:
    struct Event {
        std::uint32_t kind = 0;
        abi::Status status = Status::Ok;
        abi::ErrorDetails* details = nullptr;
    };

    struct Traits {
        using Event = StreamReader::Event;

        static Status take(abi::Token subscription, Event* event) {
            abi::StreamEvent taken{};
            const auto status = static_cast<Status>(polyglue_stream_take(subscription, &taken, nullptr));
            event->kind = taken.kind;
            event->status = taken.status;

            if (status == Status::NotReady) {
                waiting.release();
            }

            return status;
        }

        static int value(Event&) { return 7; }

        static void clear(Event&) {}
    };

    using Source = StreamSource<int, Traits>;

    static inline std::counting_semaphore<> waiting{0};

    static void check(bool condition, int line) {
        if (!condition) {
            std::fprintf(stderr, "stream-reader failed at line %d\n", line);
            std::abort();
        }
    }

    static Source open(abi::Token& producer) {
        abi::Token context{};
        abi::Token source{};
        check(polyglue_runtime_context(&context, nullptr) == Status::Ok, __LINE__);
        check(polyglue_stream_create(context, 4, &producer, &source, nullptr) == Status::Ok, __LINE__);
        return detail::StreamAbi::adopt<Source>(&source);
    }

    // The core frees demand its producer used, so a second request after the largest one is valid and must not wrap the count of the reader.
    static void keepsItsDemandWhenItSaturates() {
        abi::Token producer{};
        abi::AsyncPayload item{};
        auto source = open(producer);
        auto subscription = source.subscribe();
        subscription.request(UINT64_MAX);
        check(polyglue_stream_offer(producer, &item, nullptr) == Status::Ok, __LINE__);
        subscription.request(1);
        check(subscription.next() == 7, __LINE__);
        check(polyglue_stream_release(producer, nullptr) == Status::Ok, __LINE__);
    }

    // A cancellation drops the watch of a waiting reader unrun, and the reader still returns.
    static void wakesWhenAnotherThreadCancels() {
        for (int round = 0; round < 200; ++round) {
            abi::Token producer{};
            auto source = open(producer);
            auto subscription = source.subscribe();
            auto status = Status::Ok;

            // clang-format off
            std::thread reader([&] {
                try {
                    (void)subscription.next();
                } catch (const RuntimeError& error) {
                    status = error.status();
                }
            });
            // clang-format on

            waiting.acquire();
            subscription.cancel();
            reader.join();
            check(status == Status::Cancelled, __LINE__);
            check(polyglue_stream_release(producer, nullptr) == Status::Ok, __LINE__);

            while (waiting.try_acquire()) {
            }
        }
    }
};

}  // namespace polyglue::tests

int main() {
    polyglue::tests::StreamReader::run();
    return 0;
}
