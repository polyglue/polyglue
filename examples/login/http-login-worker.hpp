#ifndef POLYGLUE_EXAMPLE_HTTP_LOGIN_WORKER_HPP
#define POLYGLUE_EXAMPLE_HTTP_LOGIN_WORKER_HPP

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "login-request.hpp"

namespace auth::login {

class HttpLoginWorker {
   public:
    explicit HttpLoginWorker(std::uint16_t port);
    ~HttpLoginWorker();

    polyglue::Status submit(LoginRequest&& request);
    void drain();

   private:
    static constexpr std::size_t maxFieldSize = 1024;

    static std::size_t writeResponse(char* data, std::size_t unit, std::size_t count, void* cookie) noexcept;
    static void authenticate(const std::string& endpoint, const LoginRequest& request);

    void run() noexcept;

    std::string storedEndpoint;
    std::mutex storedMutex;
    std::condition_variable ready;
    bool closing = false;
    std::optional<LoginRequest> pending;
    std::thread storedWorker;
};

}  // namespace auth::login

#endif
