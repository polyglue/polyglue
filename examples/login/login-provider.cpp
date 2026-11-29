#include <curl/curl.h>

#include <memory>

#include <polyglue/dart-attachment.hpp>

#include "http-login-worker.hpp"

namespace {

class Login final : public auth::LoginService::Provider {
   public:
    explicit Login(HttpLoginWorker& worker) noexcept : worker_(worker) {}

    void login(std::string email, std::string password, polyglue::Completion<polyglue::Result<auth::Session, auth::LoginError>> completion) override {
        LoginRequest request{std::move(email), std::move(password), std::move(completion)};
        const auto status = worker_.submit(std::move(request));

        if (status != PG_OK) {
            (void)request.completion.fail(status);
        }
    }

   private:
    HttpLoginWorker& worker_;
};

}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_login_start_worker(std::uint16_t port, HttpLoginWorker** result) noexcept {
    if (port == 0 || result == nullptr || *result != nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        return PG_PROVIDER_FAILED;
    }

    try {
        *result = new HttpLoginWorker(port);
        return PG_OK;
    } catch (...) {
        curl_global_cleanup();
        return PG_RESOURCE_EXHAUSTED;
    }
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_login_bind(HttpLoginWorker* worker, const pg_token* context, pg_token* owner) noexcept {
    if (worker == nullptr || context == nullptr || owner == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    try {
        std::unique_ptr<auth::LoginService::Provider> provider = std::make_unique<Login>(*worker);
        return auth::LoginService::bind(*context, provider, owner);
    } catch (const std::bad_alloc&) {
        return PG_RESOURCE_EXHAUSTED;
    }
}

extern "C" PG_DART_EXPORT void PG_CALL pg_login_drain(HttpLoginWorker* worker) {
    worker->drain();
}

extern "C" PG_DART_EXPORT void PG_CALL pg_login_release_worker(HttpLoginWorker* worker) {
    delete worker;
    curl_global_cleanup();
}
