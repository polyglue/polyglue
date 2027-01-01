#include <polyglue/bridge.h>

#include <chrono>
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

// The C++ reader of a stream.
class StreamReader {
   public:
    static void run() {
        keepsItsDemandWhenItSaturates();
        wakesWhenAnotherThreadCancels();
        failsAfterItsHostCloses();
    }

   private:
    using Source = StreamSource<int>;

    static inline std::binary_semaphore waiting{0};

    static void check(bool condition, int line) {
        if (!condition) {
            std::fprintf(stderr, "stream-reader failed at line %d\n", line);
            std::abort();
        }
    }

    // The core frees demand its producer used, so a second request after the largest one is valid and must not wrap the count of the reader.
    static void keepsItsDemandWhenItSaturates() {
        auto [producer, source] = Source::create(4);
        auto subscription = source.subscribe();
        subscription.request(UINT64_MAX);
        check(producer.offer(7) == Status::Ok, __LINE__);
        subscription.request(1);
        check(subscription.next() == 7, __LINE__);
    }

    // A cancellation drops the watch of a waiting reader unrun, and the reader still returns. The producer hears the request of the reader, which waits next, and every other round gives it time to do so.
    static void wakesWhenAnotherThreadCancels() {
        for (int round = 0; round < 200; ++round) {
            auto [producer, source] = Source::create(4);
            auto subscription = source.subscribe();
            auto status = Status::Ok;
            check(producer.watch([] { waiting.release(); }) == Status::Ok, __LINE__);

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
            std::this_thread::sleep_for(std::chrono::microseconds(round % 2 == 0 ? 0 : 100));
            subscription.cancel();
            reader.join();
            check(status == Status::Cancelled, __LINE__);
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
        auto read = Source::create(4);
        auto unread = Source::create(4);
        auto leaving = Source::create(4);
        auto subscription = read.second.subscribe();
        auto received = detail::StreamAbi::adopt<int>(detail::StreamAbi::release(unread.second));
        const auto moved = detail::StreamAbi::release(leaving.second);
        check(host.scope(nullptr, scope) == Status::Ok && polyglue_attachment_hold(scope, moved, nullptr) == Status::Ok, __LINE__);

        check(polyglue_runtime_attachment_close(0, nullptr) == Status::Ok, __LINE__);
        check(failure([&] { subscription.request(1); }) == Status::ClosedAttachment, __LINE__);
        check(failure([&] { (void)received.subscribe(); }) == Status::ClosedAttachment, __LINE__);
        // Nobody can read the unread stream any more, so its producer stops, while the one that another host holds goes on.
        check(unread.first.offer(1) == Status::Cancelled && leaving.first.offer(1) == Status::NotReady, __LINE__);

        abi::Token subscribed{};
        check(polyglue_stream_subscribe(moved, &subscribed, nullptr) == Status::Ok, __LINE__);
        check(polyglue_stream_release(subscribed, nullptr) == Status::Ok && polyglue_stream_release(moved, nullptr) == Status::Ok, __LINE__);
        check(host.close(0) == Status::Ok, __LINE__);
    }
};

}  // namespace polyglue::tests

int main() {
    polyglue::tests::StreamReader::run();
    return 0;
}
