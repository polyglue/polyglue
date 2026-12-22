#ifndef SAMPLE_TRANSPORT_TRANSPORT_SCENARIOS_HPP
#define SAMPLE_TRANSPORT_TRANSPORT_SCENARIOS_HPP

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <stdexcept>
#include <string>
#include <transport.hpp>
#include <utility>
#include <vector>

#include "detached-check.hpp"

namespace sample::transport {

// The fixture cases a managed HttpTransport must pass. Every request is awaited, never waited for, so a transport that completes on the caller's own event loop, as Dart and JavaScript do, keeps running.
class TransportScenarios {
   public:
    static constexpr int overlapping = 8;
    static constexpr std::chrono::milliseconds overlapBudget{1500};

    static DetachedCheck run(std::int32_t port, polyglue::Completion<std::string> completion) {
        try {
            const auto transport = polyglue::ServiceRegistry::get<HttpTransport>();
            const auto base = "http://127.0.0.1:" + std::to_string(port);

            const auto hello = co_await transport->fetch(request(base + "/hello", "GET"), std::nullopt);
            require(hello.status == 200 && text(hello.body) == "hello", "a plain response arrives whole");

            const auto chunks = co_await transport->fetch(request(base + "/chunks", "GET"), std::nullopt);
            require(chunks.status == 200 && text(chunks.body) == "hello, chunks", "a chunked body split across writes arrives whole");

            const auto missing = co_await transport->fetch(request(base + "/missing", "GET"), std::nullopt);
            require(missing.status == 404 && text(missing.body) == "missing", "a 404 is still a reply");

            const std::vector<std::uint8_t> payload{0, 1, 2, 254, 255};
            const auto echoed = co_await transport->fetch(request(base + "/echo", "POST"), payload);
            require(echoed.body == payload && header(echoed, "x-body") == "present" && header(echoed, "x-method") == "POST", "a sent body reaches the server and comes back unchanged");

            const auto empty = co_await transport->fetch(request(base + "/echo", "POST"), std::vector<std::uint8_t>{});
            require(empty.body.empty() && header(empty, "x-body") == "present", "an empty body is still a body");

            const auto absent = co_await transport->fetch(request(base + "/echo", "GET"), std::nullopt);
            require(absent.body.empty() && header(absent, "x-body") == "absent", "an absent body sends no body");

            auto failed = false;

            try {
                (void)co_await transport->fetch(request(base + "/disconnect", "GET"), std::nullopt);
            } catch (const polyglue::RuntimeError&) {
                failed = true;
            }

            require(failed, "a body cut short by a disconnect fails the fetch");

            // The server holds the reply until the cancelled fetch has settled, so the late reply always reaches a call that already ended.
            auto held = transport->fetch(request(base + "/hold", "GET"), std::nullopt);
            (void)co_await transport->fetch(request(base + "/held", "GET"), std::nullopt);
            require(held.cancel() == polyglue::Status::Ok, "a fetch in flight accepts a cancellation");
            auto outcome = polyglue::Status::Ok;

            try {
                (void)co_await held;
            } catch (const polyglue::RuntimeError& error) {
                outcome = error.status();
            }

            require(outcome == polyglue::Status::Cancelled, "a cancelled fetch ends as cancelled");
            const auto released = co_await transport->fetch(request(base + "/release", "GET"), std::nullopt);
            require(text(released.body) == "released", "the transport keeps working after a cancelled fetch");

            const auto started = std::chrono::steady_clock::now();
            std::vector<polyglue::Future<HttpReply>> pending;

            for (int index = 0; index < overlapping; ++index) {
                pending.push_back(transport->fetch(request(base + "/delay", "GET"), std::nullopt));
            }

            for (auto& reply : pending) {
                const auto late = co_await reply;
                require(late.status == 200 && text(late.body) == "late", "a delayed reply arrives");
            }

            const auto elapsed = std::chrono::steady_clock::now() - started;
            require(elapsed < overlapBudget, "delayed requests overlap instead of running one after another");
            (void)completion.complete("plain, chunked, 404, echo, empty, disconnect, cancelled and " + std::to_string(overlapping) + " overlapping requests");
        } catch (const polyglue::RuntimeError& error) {
            (void)completion.fail(error.status(), error.what());
        } catch (const std::exception& error) {
            (void)completion.fail(polyglue::Status::ProviderFailed, error.what());
        }
    }

   private:
    static HttpRequest request(std::string url, std::string method) {
        return HttpRequest{std::move(url), std::move(method), {}};
    }

    static std::string text(const std::vector<std::uint8_t>& body) {
        return std::string(body.begin(), body.end());
    }

    // Header names compare without case, because transports such as fetch report them in lowercase.
    static std::string header(const HttpReply& reply, const std::string& name) {
        const auto matches = [&name](const HttpHeader& field) {
            return std::ranges::equal(field.name, name, [](char left, char right) { return lower(left) == lower(right); });
        };
        const auto found = std::ranges::find_if(reply.headers, matches);
        return found == reply.headers.end() ? std::string{} : found->value;
    }

    static char lower(char value) {
        return value >= 'A' && value <= 'Z' ? static_cast<char>(value - 'A' + 'a') : value;
    }

    static void require(bool condition, const char* expectation) {
        if (!condition) {
            throw std::runtime_error(std::string("expected: ") + expectation);
        }
    }
};

}  // namespace sample::transport

#endif
