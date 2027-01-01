#ifndef SAMPLE_HTTP_CPP_HTTP_CLIENT_HPP
#define SAMPLE_HTTP_CPP_HTTP_CLIENT_HPP

#include <chrono>
#include <cstddef>
#include <http/HttpClient.hpp>
#include <http/HttpExchange.hpp>
#include <http/HttpRequest.hpp>
#include <memory>
#include <polyglue/async.hpp>
#include <polyglue/data-ref.hpp>
#include <string>
#include <utility>

#include "http-connection.hpp"
#include "socket-loop.hpp"
#include "url-target.hpp"

namespace sample::http {

// The C++ provider of HttpClient. It validates and snapshots each request on the caller's thread, then hands it to its own socket loop.
class CppHttpClient final : public HttpClient {
   public:
    static constexpr std::size_t responseBudget = 16 * 1024 * 1024;

    explicit CppHttpClient(std::chrono::nanoseconds deadline) : storedDeadline(deadline) {}

    void request(HttpRequest input, polyglue::Completion<std::shared_ptr<HttpExchange>> completion) override {
        start(input, nullptr, std::move(completion));
    }

    void send(HttpRequest input, polyglue::DataRef body, polyglue::Completion<std::shared_ptr<HttpExchange>> completion) override {
        start(input, &body, std::move(completion));
    }

   private:
    void start(const HttpRequest& input, const polyglue::DataRef* body, polyglue::Completion<std::shared_ptr<HttpExchange>> completion) {
        UrlTarget target;
        std::string request;

        if (!UrlTarget::parse(input.url, target) || !CppHttpClient::format(input, target, body, request)) {
            completion.fail(polyglue::Status::InvalidArgument);
            return;
        }

        const auto deadline = std::chrono::steady_clock::now() + storedDeadline;
        loop.submit(std::make_unique<HttpConnection>(std::move(target), std::move(request), deadline, responseBudget, std::move(completion)));
    }

    // Writes the request line, the caller's headers in order and, only when a body is present, its length and bytes.
    static bool format(const HttpRequest& input, const UrlTarget& target, const polyglue::DataRef* body, std::string& request) {
        if (!CppHttpClient::token(input.method)) {
            return false;
        }

        request = input.method + " " + target.path + " HTTP/1.1\r\nHost: " + target.host + ":" + std::to_string(target.port) + "\r\nConnection: close\r\n";

        for (const auto& header : input.headers) {
            if (!CppHttpClient::token(header.name) || header.value.find_first_of("\r\n") != std::string::npos) {
                return false;
            }

            request += header.name + ": " + header.value + "\r\n";
        }

        if (body == nullptr) {
            request += "\r\n";
            return true;
        }

        const auto bytes = body->bytes();
        request += "Content-Length: " + std::to_string(bytes.size()) + "\r\n\r\n";
        request.append(bytes.begin(), bytes.end());
        return true;
    }

    static bool token(const std::string& text) {
        return !text.empty() && text.find_first_of(" \t\r\n:") == std::string::npos;
    }

    std::chrono::nanoseconds storedDeadline;
    SocketLoop loop;
};

}  // namespace sample::http

#endif
