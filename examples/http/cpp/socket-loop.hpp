#ifndef SAMPLE_HTTP_SOCKET_LOOP_HPP
#define SAMPLE_HTTP_SOCKET_LOOP_HPP

#include <memory>
#include <thread>
#include <utility>

#include "socket-loop-state.hpp"

namespace sample::http {

// One I/O thread per client drives every request on nonblocking sockets with poll. A request never gets a thread of its own, and no caller waits for the network.
class SocketLoop {
   public:
    SocketLoop() : state(std::make_shared<SocketLoopState>()) {
        std::thread([shared = state] { shared->run(); }).detach();
    }

    SocketLoop(const SocketLoop&) = delete;
    SocketLoop& operator=(const SocketLoop&) = delete;

    // The client can go away from inside a completion on the I/O thread, so this only asks the thread to stop. The thread settles what it still holds and then drops its share of the state.
    ~SocketLoop() {
        state->stop();
    }

    void submit(std::unique_ptr<HttpConnection> connection) {
        state->submit(std::move(connection));
    }

   private:
    std::shared_ptr<SocketLoopState> state;
};

}  // namespace sample::http

#endif
