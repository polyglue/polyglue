#ifndef SAMPLE_HTTP_CPP_HTTP_EXCHANGE_HPP
#define SAMPLE_HTTP_CPP_HTTP_EXCHANGE_HPP

#include <cstdint>
#include <http/HttpExchange.hpp>
#include <http/HttpHeader.hpp>
#include <polyglue/data-ref.hpp>
#include <utility>
#include <vector>

namespace sample::http {

// A finished response. It owns its headers and its body, which is an initialized DataRef even when the response has no bytes.
class CppHttpExchange final : public HttpExchange {
   public:
    CppHttpExchange(std::int32_t status, std::vector<HttpHeader> headers, polyglue::DataRef body) : storedStatus(status), storedHeaders(std::move(headers)), storedBody(std::move(body)) {}

    std::int32_t status() override {
        return storedStatus;
    }

    std::vector<HttpHeader> headers() override {
        return storedHeaders;
    }

    polyglue::DataRef body() override {
        return storedBody;
    }

   private:
    std::int32_t storedStatus;
    std::vector<HttpHeader> storedHeaders;
    polyglue::DataRef storedBody;
};

}  // namespace sample::http

#endif
