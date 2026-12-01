#include "http-login-worker.hpp"

#include <curl/curl.h>

#include <memory>

namespace auth::login {

using LoginResult = polyglue::Result<Session, LoginError>;

std::size_t HttpLoginWorker::writeResponse(char* data, std::size_t unit, std::size_t count, void* cookie) noexcept {
    auto& response = *static_cast<std::string*>(cookie);

    if (unit != 1 || count > maxFieldSize - response.size()) {
        return 0;
    }

    try {
        response.append(data, count);
        return count;
    } catch (...) {
        return 0;
    }
}

void HttpLoginWorker::authenticate(const std::string& endpoint, const LoginRequest& request) {
    const std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);

    if (!curl) {
        (void)request.completion.fail(polyglue::Status::ResourceExhausted);
        return;
    }

    const auto escape = [&](const std::string& value) {
        return std::unique_ptr<char, decltype(&curl_free)>(curl_easy_escape(curl.get(), value.c_str(), static_cast<int>(value.size())), curl_free);
    };
    const auto email = escape(request.email);
    const auto password = escape(request.password);

    if (!email || !password) {
        (void)request.completion.fail(polyglue::Status::ResourceExhausted);
        return;
    }

    const auto body = std::string("email=") + email.get() + "&password=" + password.get();
    std::string response;
    const auto configure = [&]<typename Value>(CURLoption option, Value value) {
        return curl_easy_setopt(curl.get(), option, value) == CURLE_OK;
    };

    if (!configure(CURLOPT_URL, endpoint.c_str()) || !configure(CURLOPT_NOPROXY, "*") || !configure(CURLOPT_NOSIGNAL, 1L) || !configure(CURLOPT_TIMEOUT_MS, 5000L) || !configure(CURLOPT_POSTFIELDS, body.c_str()) || !configure(CURLOPT_WRITEFUNCTION, writeResponse) || !configure(CURLOPT_WRITEDATA, &response)) {
        (void)request.completion.fail(polyglue::Status::InternalError);
        return;
    }

    long status = 0;

    if (curl_easy_perform(curl.get()) != CURLE_OK || curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &status) != CURLE_OK) {
        (void)request.completion.fail(polyglue::Status::ProviderFailed);
        return;
    }

    switch (status) {
        case 200:
            if (response.empty()) {
                (void)request.completion.fail(polyglue::Status::InvalidDescriptor);
                return;
            }

            (void)request.completion.complete(LoginResult::success(Session{std::move(response)}));
            return;
        case 401:
            (void)request.completion.complete(LoginResult::failure(LoginError::InvalidCredentials));
            return;
        case 503:
            (void)request.completion.complete(LoginResult::failure(LoginError::Unavailable));
            return;
        default:
            (void)request.completion.fail(polyglue::Status::ProviderFailed);
    }
}


HttpLoginWorker::HttpLoginWorker(std::uint16_t port) : storedEndpoint("http://127.0.0.1:" + std::to_string(port) + "/login"), storedWorker(&HttpLoginWorker::run, this) {}

HttpLoginWorker::~HttpLoginWorker() {
    drain();
}

polyglue::Status HttpLoginWorker::submit(LoginRequest&& request) {
    {
        const std::lock_guard lock(storedMutex);

        if (closing) {
            return polyglue::Status::InvalidState;
        }

        if (pending) {
            return polyglue::Status::SchedulerRejected;
        }

        if (request.email.size() > maxFieldSize || request.password.size() > maxFieldSize) {
            return polyglue::Status::InvalidArgument;
        }

        pending.emplace(std::move(request));
    }

    ready.notify_one();
    return polyglue::Status::Ok;
}

void HttpLoginWorker::drain() {
    {
        const std::lock_guard lock(storedMutex);
        closing = true;
    }

    ready.notify_one();

    if (storedWorker.joinable()) {
        storedWorker.join();
    }
}

void HttpLoginWorker::run() noexcept {
    for (;;) {
        std::optional<LoginRequest> request;

        {
            std::unique_lock lock(storedMutex);
            ready.wait(lock, [this] { return pending.has_value() || closing; });

            if (!pending) {
                return;
            }

            request.emplace(std::move(*pending));
            pending.reset();
        }

        try {
            if (!request->completion.cancelled()) {
                authenticate(storedEndpoint, *request);
            }
        } catch (const std::bad_alloc&) {
            (void)request->completion.fail(polyglue::Status::ResourceExhausted);
        } catch (...) {
            (void)request->completion.fail(polyglue::Status::ProviderFailed);
        }
    }
}

}  // namespace auth::login
