#ifndef SAMPLE_TRANSPORT_REPLACEMENT_SCENARIO_HPP
#define SAMPLE_TRANSPORT_REPLACEMENT_SCENARIO_HPP

#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <transport.hpp>
#include <utility>

#include "detached-check.hpp"
#include "fixed-transport.hpp"

namespace sample::transport {

// Replaces a managed transport while one of its fetches is in flight. The fetch stays with the transport that started it, and every new request reaches the replacement.
class ReplacementScenario {
   public:
    static DetachedCheck replace(std::int32_t port, polyglue::Completion<void> completion) {
        try {
            const auto transport = polyglue::ServiceRegistry::get<HttpTransport>();
            const auto base = "http://127.0.0.1:" + std::to_string(port);
            pending = transport->fetch(HttpRequest{base + "/hold", "GET", {}}, std::nullopt);
            (void)co_await transport->fetch(HttpRequest{base + "/held", "GET", {}}, std::nullopt);
            polyglue::ServiceRegistry::set<HttpTransport>(std::make_shared<FixedTransport>());
            (void)completion.complete();
        } catch (const std::exception& error) {
            fail(completion, error);
        }
    }

    static DetachedCheck fetch(std::string url, polyglue::Completion<std::string> completion) {
        try {
            const auto reply = co_await polyglue::ServiceRegistry::get<HttpTransport>()->fetch(HttpRequest{std::move(url), "GET", {}}, std::nullopt);
            (void)completion.complete(std::string(reply.body.begin(), reply.body.end()));
        } catch (const std::exception& error) {
            fail(completion, error);
        }
    }

    static DetachedCheck finish(polyglue::Completion<std::string> completion) {
        try {
            auto held = std::move(pending.value());
            pending.reset();
            polyglue::ServiceRegistry::clear<HttpTransport>();
            const auto reply = co_await held;
            (void)completion.complete(std::string(reply.body.begin(), reply.body.end()));
        } catch (const std::exception& error) {
            fail(completion, error);
        }
    }

   private:
    // The caller runs the three steps one after another, so no two of them use the fetch at once.
    static inline std::optional<polyglue::Future<HttpReply>> pending;

    template <typename Value>
    static void fail(const polyglue::Completion<Value>& completion, const std::exception& error) {
        const auto* failure = dynamic_cast<const polyglue::RuntimeError*>(&error);
        (void)completion.fail(failure == nullptr ? polyglue::Status::ProviderFailed : failure->status(), error.what());
    }
};

}  // namespace sample::transport

#endif
