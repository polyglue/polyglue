#ifndef SAMPLE_BLOCKING_BLOCKING_SOCKET_HPP
#define SAMPLE_BLOCKING_BLOCKING_SOCKET_HPP

#include <stdexcept>
#include <string>
#include <string_view>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

namespace sample::blocking {

// One blocking TCP connection that closes when it goes out of scope. Every send and receive waits on the calling thread, with a ten-second timeout so a silent server fails the call instead of hanging it.
class BlockingSocket final {
   public:
#ifdef _WIN32
    using Handle = SOCKET;
    static constexpr Handle invalid = INVALID_SOCKET;
#else
    using Handle = int;
    static constexpr Handle invalid = -1;
#endif

    BlockingSocket(const std::string& host, const std::string& port) {
        BlockingSocket::startup();
        addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* addresses = nullptr;

        if (getaddrinfo(host.c_str(), port.c_str(), &hints, &addresses) != 0) {
            throw std::runtime_error("The host name could not be resolved");
        }

        for (const addrinfo* address = addresses; address != nullptr && handle == invalid; address = address->ai_next) {
            const Handle candidate = socket(address->ai_family, address->ai_socktype, address->ai_protocol);

            if (candidate == invalid) {
                continue;
            }

            if (connect(candidate, address->ai_addr, static_cast<int>(address->ai_addrlen)) == 0) {
                handle = candidate;
            } else {
                BlockingSocket::closeHandle(candidate);
            }
        }

        freeaddrinfo(addresses);

        if (handle == invalid) {
            throw std::runtime_error("The connection was refused");
        }

        setTimeout();
    }

    BlockingSocket(const BlockingSocket&) = delete;
    BlockingSocket& operator=(const BlockingSocket&) = delete;

    ~BlockingSocket() {
        BlockingSocket::closeHandle(handle);
    }

    void sendAll(std::string_view data) const {
        while (!data.empty()) {
            const auto sent = send(handle, data.data(), static_cast<int>(data.size()), 0);

            if (sent <= 0) {
                throw std::runtime_error("The request could not be sent");
            }

            data.remove_prefix(static_cast<std::size_t>(sent));
        }
    }

    // The server closes the connection after the reply, so the reply is everything up to the end of the stream.
    std::string receiveAll() const {
        std::string reply;
        char buffer[4096];

        while (true) {
            const auto received = recv(handle, buffer, static_cast<int>(sizeof(buffer)), 0);

            if (received < 0) {
                throw std::runtime_error("The reply could not be received");
            }

            if (received == 0) {
                return reply;
            }

            reply.append(buffer, static_cast<std::size_t>(received));
        }
    }

   private:
    // Winsock needs one startup per process before the first socket. Every later call only counts a reference, which the process keeps until it exits.
    static void startup() {
#ifdef _WIN32
        WSADATA data;

        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            throw std::runtime_error("Winsock could not start");
        }
#endif
    }

    static void closeHandle(Handle value) {
        if (value == invalid) {
            return;
        }

#ifdef _WIN32
        closesocket(value);
#else
        close(value);
#endif
    }

    void setTimeout() const {
#ifdef _WIN32
        const DWORD timeout = 10000;
#else
        const timeval timeout{10, 0};
#endif
        setsockopt(handle, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), static_cast<int>(sizeof(timeout)));
        setsockopt(handle, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), static_cast<int>(sizeof(timeout)));
    }

    Handle handle = invalid;
};

}  // namespace sample::blocking

#endif
