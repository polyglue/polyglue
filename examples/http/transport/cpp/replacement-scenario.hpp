#ifndef SAMPLE_TRANSPORT_REPLACEMENT_SCENARIO_HPP
#define SAMPLE_TRANSPORT_REPLACEMENT_SCENARIO_HPP

#include <cstdint>
#include <memory>
#include <optional>
#include <polyglue/service-registry.hpp>
#include <polyglue/task.hpp>
#include <string>
#include <transport/HttpReply.hpp>
#include <transport/HttpRequest.hpp>
#include <transport/HttpTransport.hpp>
#include <utility>

#include "fixed-transport.hpp"

namespace sample::transport {

// Replaces a managed transport while one of its fetches is in flight. The fetch stays with the transport that started it, and every new request reaches the replacement.
class ReplacementScenario {
   public:
    static polyglue::Task<> replace(std::int32_t port) {
        const auto transport = polyglue::ServiceRegistry::get<HttpTransport>();
        const auto base = "http://127.0.0.1:" + std::to_string(port);
        pending = transport->fetch(HttpRequest{base + "/hold", "GET", {}}, std::nullopt);
        (void)co_await transport->fetch(HttpRequest{base + "/held", "GET", {}}, std::nullopt);
        polyglue::ServiceRegistry::set<HttpTransport>(std::make_shared<FixedTransport>());
    }

    static polyglue::Task<std::string> fetch(std::string url) {
        const auto reply = co_await polyglue::ServiceRegistry::get<HttpTransport>()->fetch(HttpRequest{std::move(url), "GET", {}}, std::nullopt);
        co_return std::string(reply.body.begin(), reply.body.end());
    }

    static polyglue::Task<std::string> finish() {
        auto held = std::move(pending.value());
        pending.reset();
        polyglue::ServiceRegistry::clear<HttpTransport>();
        const auto reply = co_await held;
        co_return std::string(reply.body.begin(), reply.body.end());
    }

   private:
    // The caller runs the three steps one after another, so no two of them use the fetch at once.
    static inline std::optional<polyglue::Future<HttpReply>> pending;
};

}  // namespace sample::transport

#endif
