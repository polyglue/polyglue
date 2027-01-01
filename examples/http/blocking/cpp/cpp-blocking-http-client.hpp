#ifndef SAMPLE_BLOCKING_CPP_BLOCKING_HTTP_CLIENT_HPP
#define SAMPLE_BLOCKING_CPP_BLOCKING_HTTP_CLIENT_HPP

#include <blocking/BlockingHttpClient.hpp>
#include <blocking/BlockingReply.hpp>
#include <blocking/NativeThread.hpp>
#include <blocking/Report.hpp>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "blocking-socket.hpp"

namespace sample::blocking {

// The C++ provider. Each request opens one connection, sends a GET with Connection: close and reads the whole reply on the calling thread. It keeps no state between calls, so any number of application workers may call it at once.
class CppBlockingHttpClient final : public BlockingHttpClient {
   public:
    BlockingReply requestBlocking(std::string url) override {
        const std::string scheme = "http://";

        if (!url.starts_with(scheme)) {
            throw std::runtime_error("Only http URLs are supported");
        }

        const auto authorityEnd = url.find('/', scheme.size());
        const auto authority = url.substr(scheme.size(), authorityEnd - scheme.size());
        const auto path = authorityEnd == std::string::npos ? std::string("/") : url.substr(authorityEnd);
        const auto colon = authority.rfind(':');
        const auto host = colon == std::string::npos ? authority : authority.substr(0, colon);
        const auto port = colon == std::string::npos ? std::string("80") : authority.substr(colon + 1);

        const BlockingSocket connection(host, port);
        connection.sendAll("GET " + path + " HTTP/1.1\r\nHost: " + authority + "\r\nConnection: close\r\n\r\n");
        const auto reply = connection.receiveAll();

        const auto headEnd = reply.find("\r\n\r\n");
        const auto statusStart = reply.find(' ');

        if (!reply.starts_with("HTTP/1.") || headEnd == std::string::npos || statusStart == std::string::npos || statusStart > headEnd) {
            throw std::runtime_error("The reply is not an HTTP/1.x response");
        }

        const auto status = std::stoi(reply.substr(statusStart + 1, 3));
        const std::vector<std::uint8_t> body(reply.begin() + static_cast<std::ptrdiff_t>(headEnd + 4), reply.end());
        return BlockingReply{status, body, NativeThread::current()};
    }

    bool requestReporting(std::string url, Report report) override { return report(requestBlocking(std::move(url)).status); }
};

}  // namespace sample::blocking

#endif
