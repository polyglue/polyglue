#include <atomic>
#include <chrono>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <thread>

#include "cpp-blocking-http-client.hpp"

namespace sample::blocking {

// Calls the blocking client from an application-owned std::thread while the main thread keeps a heartbeat. The fixture delays its reply by 0.3 seconds, so the heartbeat proves the main thread never waited on the request.
class WorkerCheck {
   public:
    static bool run(const std::string& port) {
        const auto client = BlockingHttpClient::create();
        const auto mainThread = NativeThread::current();
        std::atomic<bool> done = false;
        std::uint64_t before = 0;
        std::uint64_t after = 0;
        BlockingReply reply{};
        std::exception_ptr failure;

        // clang-format off
        std::thread worker([&] {
            before = NativeThread::current();

            try {
                reply = client->requestBlocking("http://127.0.0.1:" + port + "/delay");
            } catch (...) {
                failure = std::current_exception();
            }

            after = NativeThread::current();
            done = true;
        });
        // clang-format on

        int heartbeats = 0;

        while (!done) {
            ++heartbeats;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        worker.join();

        const std::string body(reply.body.begin(), reply.body.end());
        const bool sameThread = reply.thread == before && after == before && before != mainThread;
        return !failure && reply.status == 200 && body == "late" && sameThread && heartbeats >= 10 && WorkerCheck::refused(*client);
    }

   private:
    // C++ holds the provider itself, so a refused connection reaches the caller as the provider's own exception. Every other language receives it as a provider failure with the same message.
    static bool refused(BlockingHttpClient& client) {
        try {
            client.requestBlocking("http://127.0.0.1:1/delay");
        } catch (const std::runtime_error& error) {
            return std::string(error.what()) == "The connection was refused";
        }

        return false;
    }
};

}  // namespace sample::blocking

int main(int argc, char** argv) {
    if (argc != 2 || !sample::blocking::WorkerCheck::run(argv[1])) {
        std::fputs("C++ blocking worker failed\n", stderr);
        return 1;
    }

    std::puts("C++ blocking worker passed");
    return 0;
}
