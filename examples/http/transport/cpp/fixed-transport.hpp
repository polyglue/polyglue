#ifndef SAMPLE_TRANSPORT_FIXED_TRANSPORT_HPP
#define SAMPLE_TRANSPORT_FIXED_TRANSPORT_HPP

#include <cstdint>
#include <optional>
#include <transport/HttpReply.hpp>
#include <transport/HttpRequest.hpp>
#include <transport/HttpTransport.hpp>
#include <vector>

namespace sample::transport {

// A C++ HttpTransport that answers at once with the URL it received. It needs no network, so it runs on every platform.
class FixedTransport final : public HttpTransport {
   public:
    void fetch(HttpRequest input, std::optional<std::vector<std::uint8_t>>, polyglue::Completion<HttpReply> completion) override {
        (void)completion.complete(HttpReply{200, {}, std::vector<std::uint8_t>(input.url.begin(), input.url.end())});
    }
};

}  // namespace sample::transport

#endif
