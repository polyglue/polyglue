#include <cstdint>
#include <functional>
#include <memory>
#include <thread>

#include "cpp-blocking-http-client.hpp"

namespace sample::blocking {

std::shared_ptr<BlockingHttpClient> BlockingHttpClient::create() {
    return std::make_shared<CppBlockingHttpClient>();
}

std::uint64_t NativeThread::current() {
    return std::hash<std::thread::id>{}(std::this_thread::get_id());
}

}  // namespace sample::blocking
