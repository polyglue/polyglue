#include <polyglue/stream.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <polyglue/host-attachment.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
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
        failsAfterItsHostCloses();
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

    static Status failure(auto&& action) {
        try {
            action();
        } catch (const RuntimeError& error) {
            return error.status();
        }

        return Status::Ok;
    }

    // A closed host asks for no item and subscribes to no stream it still holds, and a source that moved to another host goes on there.
    static void failsAfterItsHostCloses() {
        detail::HostAttachment host([](void*) noexcept -> std::uint8_t { return 1; });
        abi::Token scope{};
        abi::Token first{};
        abi::Token second{};
        abi::Token third{};
        abi::Token moved{};
        auto read = open(first);
        auto unread = open(second);
        auto subscription = read.subscribe();
        auto leaving = open(third);
        moved = detail::StreamAbi::release(leaving);
        check(host.scope(nullptr, scope) == Status::Ok && polyglue_attachment_hold(scope, moved, nullptr) == Status::Ok, __LINE__);

        check(polyglue_runtime_attachment_close(0, nullptr) == Status::Ok, __LINE__);
        check(failure([&] { subscription.request(1); }) == Status::ClosedAttachment, __LINE__);
        check(failure([&] { (void)unread.subscribe(); }) == Status::ClosedAttachment, __LINE__);

        abi::Token subscribed{};
        check(polyglue_stream_subscribe(moved, &subscribed, nullptr) == Status::Ok, __LINE__);
        check(polyglue_stream_release(subscribed, nullptr) == Status::Ok && polyglue_stream_release(moved, nullptr) == Status::Ok, __LINE__);
        check(host.close(0) == Status::Ok, __LINE__);

        for (const auto producer : {first, second, third}) {
            check(polyglue_stream_release(producer, nullptr) == Status::Ok, __LINE__);
        }
    }
};

}  // namespace polyglue::tests

int main() {
    polyglue::tests::StreamReader::run();
    return 0;
}
