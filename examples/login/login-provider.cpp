#include <curl/curl.h>

#include <auth/LoginError.hpp>
#include <auth/LoginService.hpp>
#include <auth/Session.hpp>
#include <memory>
#include <polyglue/dart/attachment.hpp>
#include <polyglue/service-registry.hpp>

#include "http-login-worker.hpp"

namespace auth::login {

class Login final : public auth::LoginService {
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

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_login_start_worker(std::uint16_t port, HttpLoginWorker** result) noexcept {
    if (port == 0 || result == nullptr || *result != nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        return polyglue::Status::ProviderFailed;
    }

    try {
        *result = new HttpLoginWorker(port);
        return polyglue::Status::Ok;
    } catch (...) {
        curl_global_cleanup();
        return polyglue::Status::ResourceExhausted;
    }
}

// Sets the HTTP login as the login service. The worker must outlive the service, so Dart clears the slot before it releases the worker.
extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_login_set_service(HttpLoginWorker* worker) noexcept {
    if (worker == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    try {
        polyglue::ServiceRegistry::set<auth::LoginService>(std::make_shared<Login>(*worker));
        return polyglue::Status::Ok;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    } catch (...) {
        return polyglue::Status::ResourceExhausted;
    }
}

extern "C" POLYGLUE_WIRE_API void POLYGLUE_CALL polyglue_login_drain(HttpLoginWorker* worker) {
    worker->drain();
}

extern "C" POLYGLUE_WIRE_API void POLYGLUE_CALL polyglue_login_release_worker(HttpLoginWorker* worker) {
    delete worker;
    curl_global_cleanup();
}
