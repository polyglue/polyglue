#ifndef POLYGLUE_EXAMPLE_HTTP_LOGIN_WORKER_HPP
#define POLYGLUE_EXAMPLE_HTTP_LOGIN_WORKER_HPP

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>

#include "login-request.hpp"

class HttpLoginWorker {
   public:
    explicit HttpLoginWorker(std::uint16_t port);
    ~HttpLoginWorker();

    polyglue_status submit(LoginRequest&& request);
    void drain();

   private:
    void run() noexcept;

    std::string storedEndpoint;
    std::mutex storedMutex;
    std::condition_variable ready;
    bool closing = false;
    std::optional<LoginRequest> pending;
    std::thread storedWorker;
};

#endif
