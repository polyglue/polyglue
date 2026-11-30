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

    std::string endpoint_;
    std::mutex mutex_;
    std::condition_variable ready_;
    bool closing_ = false;
    std::optional<LoginRequest> pending_;
    std::thread worker_;
};

#endif
