#include "socket-loop-state.hpp"

#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <exception>
#include <span>
#include <string>
#include <utility>

#include "cpp-http-exchange.hpp"

namespace sample::http {

SocketLoopState::SocketLoopState() {
    int ends[2] = {-1, -1};

    if (::pipe(ends) != 0) {
        throw polyglue::RuntimeError(polyglue::Status::ResourceExhausted);
    }

    wakeRead = ends[0];
    wakeWrite = ends[1];
    ::fcntl(wakeRead, F_SETFL, ::fcntl(wakeRead, F_GETFL) | O_NONBLOCK);
    ::fcntl(wakeWrite, F_SETFL, ::fcntl(wakeWrite, F_GETFL) | O_NONBLOCK);
}

SocketLoopState::~SocketLoopState() {
    ::close(wakeRead);
    ::close(wakeWrite);
}

void SocketLoopState::stop() {
    stopping.store(true);
    wake();
}

void SocketLoopState::submit(std::unique_ptr<HttpConnection> connection) {
    {
        const std::lock_guard guard(lock);
        incoming.push_back(std::move(connection));
    }

    wake();
}

void SocketLoopState::wake() {
    const char signal = 1;
    [[maybe_unused]] const auto written = ::write(wakeWrite, &signal, 1);
}

void SocketLoopState::run() {
    std::vector<std::unique_ptr<HttpConnection>> active;

    while (!stopping.load()) {
        {
            const std::lock_guard guard(lock);

            for (auto& connection : incoming) {
                active.push_back(std::move(connection));
            }

            incoming.clear();
        }

        for (auto& connection : active) {
            if (connection->phase == HttpConnection::Phase::Start) {
                begin(*connection);
            }
        }

        std::erase_if(active, [](const auto& connection) { return connection->done; });
        std::vector<pollfd> watched{{wakeRead, POLLIN, 0}};

        for (const auto& connection : active) {
            const short events = connection->phase == HttpConnection::Phase::Receive ? POLLIN : POLLOUT;
            watched.push_back({connection->socket, events, 0});
        }

        // A short poll timeout lets the loop notice cancellation and deadlines, which have no file descriptor.
        ::poll(watched.data(), static_cast<nfds_t>(watched.size()), 10);
        std::array<char, 64> drained{};

        while (::read(wakeRead, drained.data(), drained.size()) > 0) {
        }

        for (std::size_t index = 0; index < active.size(); ++index) {
            if (watched[index + 1].revents != 0) {
                drive(*active[index], watched[index + 1].revents);
            }
        }

        const auto now = std::chrono::steady_clock::now();

        for (auto& connection : active) {
            if (connection->done) {
                continue;
            }

            if (connection->completion.cancelled()) {
                fail(*connection, polyglue::Status::Cancelled);
            } else if (now >= connection->deadline) {
                fail(*connection, polyglue::Status::DeadlineExceeded);
            }
        }

        std::erase_if(active, [](const auto& connection) { return connection->done; });
    }

    // A client that goes away settles every request it still holds, so no caller waits forever.
    {
        const std::lock_guard guard(lock);

        for (auto& connection : incoming) {
            active.push_back(std::move(connection));
        }

        incoming.clear();
    }

    for (auto& connection : active) {
        fail(*connection, polyglue::Status::Cancelled);
    }
}

void SocketLoopState::begin(HttpConnection& connection) {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    const auto port = std::to_string(connection.target.port);

    if (::getaddrinfo(connection.target.host.c_str(), port.c_str(), &hints, &found) != 0 || found == nullptr) {
        fail(connection, polyglue::Status::ProviderFailed);
        return;
    }

    connection.socket = ::socket(found->ai_family, found->ai_socktype, found->ai_protocol);

    if (connection.socket < 0) {
        ::freeaddrinfo(found);
        fail(connection, polyglue::Status::ResourceExhausted);
        return;
    }

    ::fcntl(connection.socket, F_SETFL, ::fcntl(connection.socket, F_GETFL) | O_NONBLOCK);
#ifdef SO_NOSIGPIPE
    const int enabled = 1;
    ::setsockopt(connection.socket, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled));
#endif
    const auto connected = ::connect(connection.socket, found->ai_addr, found->ai_addrlen);
    ::freeaddrinfo(found);

    if (connected == 0) {
        connection.phase = HttpConnection::Phase::Send;
        return;
    }

    if (errno != EINPROGRESS) {
        fail(connection, polyglue::Status::ProviderFailed);
        return;
    }

    connection.phase = HttpConnection::Phase::Connect;
}

bool SocketLoopState::drive(HttpConnection& connection, short events) {
    if (connection.phase == HttpConnection::Phase::Connect) {
        int error = 0;
        socklen_t size = sizeof(error);

        if (::getsockopt(connection.socket, SOL_SOCKET, SO_ERROR, &error, &size) != 0 || error != 0) {
            fail(connection, polyglue::Status::ProviderFailed);
            return true;
        }

        connection.phase = HttpConnection::Phase::Send;
    }

    if (connection.phase == HttpConnection::Phase::Send) {
#ifdef MSG_NOSIGNAL
        constexpr int flags = MSG_NOSIGNAL;
#else
        constexpr int flags = 0;
#endif
        const auto remaining = connection.request.size() - connection.sent;
        const auto written = ::send(connection.socket, connection.request.data() + connection.sent, remaining, flags);

        if (written < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
            fail(connection, polyglue::Status::ProviderFailed);
            return true;
        }

        connection.sent += written > 0 ? static_cast<std::size_t>(written) : 0;

        if (connection.sent == connection.request.size()) {
            connection.phase = HttpConnection::Phase::Receive;
        }

        return false;
    }

    if ((events & (POLLIN | POLLHUP | POLLERR)) != 0) {
        receive(connection);
    }

    return connection.done;
}

void SocketLoopState::receive(HttpConnection& connection) {
    std::array<std::uint8_t, 16 * 1024> buffer{};

    while (!connection.done) {
        const auto count = ::recv(connection.socket, buffer.data(), buffer.size(), 0);

        if (count < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                fail(connection, polyglue::Status::ProviderFailed);
            }

            return;
        }

        const auto progress = count == 0 ? connection.parser.finish() : connection.parser.feed(std::span(buffer.data(), static_cast<std::size_t>(count)));

        if (progress == ResponseParser::Progress::Done) {
            respond(connection);
        } else if (progress == ResponseParser::Progress::TooLarge) {
            fail(connection, polyglue::Status::ResourceExhausted);
        } else if (progress == ResponseParser::Progress::Invalid || count == 0) {
            fail(connection, polyglue::Status::ProviderFailed);
        }
    }
}

// The response body is copied once out of the socket buffer into the DataRef the caller receives.
void SocketLoopState::respond(HttpConnection& connection) {
    try {
        auto body = polyglue::DataRef::copy(connection.parser.body);
        std::shared_ptr<HttpExchange> exchange = std::make_shared<CppHttpExchange>(connection.parser.status, std::move(connection.parser.headers), std::move(body));
        connection.completion.complete(std::move(exchange));
        close(connection);
        connection.done = true;
    } catch (const std::exception&) {
        fail(connection, polyglue::Status::ResourceExhausted);
    }
}

void SocketLoopState::fail(HttpConnection& connection, polyglue::Status status) {
    connection.completion.fail(status);
    close(connection);
    connection.done = true;
}

void SocketLoopState::close(HttpConnection& connection) {
    if (connection.socket >= 0) {
        ::close(connection.socket);
        connection.socket = -1;
    }
}

}  // namespace sample::http
