#include <curl/curl.h>

#include <memory>

#include <polyglue/dart-attachment.hpp>

#include "http-login-worker.hpp"

namespace auth::login {

class Login final : public auth::LoginService::Provider {
   public:
    explicit Login(HttpLoginWorker& worker) noexcept : storedWorker(worker) {}

    void login(std::string email, std::string password, polyglue::Completion<polyglue::Result<auth::Session, auth::LoginError>> completion) override {
        LoginRequest request{std::move(email), std::move(password), std::move(completion)};
        const auto status = storedWorker.submit(std::move(request));

        if (status != polyglue::Status::Ok) {
            (void)request.completion.fail(status);
        }
    }

   private:
    HttpLoginWorker& storedWorker;
};

}  // namespace auth::login

using auth::login::HttpLoginWorker;
using auth::login::Login;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_login_start_worker(std::uint16_t port, HttpLoginWorker** result) noexcept {
    if (port == 0 || result == nullptr || *result != nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    try {
        *result = new HttpLoginWorker(port);
        return POLYGLUE_OK;
    } catch (...) {
        curl_global_cleanup();
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_login_bind(HttpLoginWorker* worker, const polyglue_token* context, polyglue_token* owner) noexcept {
    if (worker == nullptr || context == nullptr || owner == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    try {
        std::unique_ptr<auth::LoginService::Provider> provider = std::make_unique<Login>(*worker);
        return auth::LoginService::bind(*context, provider, owner);
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }
}

extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_login_drain(HttpLoginWorker* worker) {
    worker->drain();
}

extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_login_release_worker(HttpLoginWorker* worker) {
    delete worker;
    curl_global_cleanup();
}
