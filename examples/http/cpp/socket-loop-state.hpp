#ifndef SAMPLE_HTTP_SOCKET_LOOP_STATE_HPP
#define SAMPLE_HTTP_SOCKET_LOOP_STATE_HPP

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

#include "http-connection.hpp"

namespace sample::http {

// The requests and wake pipe of one socket loop. The I/O thread shares ownership of it, so the last owner can be released on any thread, the I/O thread included.
class SocketLoopState {
   public:
    SocketLoopState();
    SocketLoopState(const SocketLoopState&) = delete;
    SocketLoopState& operator=(const SocketLoopState&) = delete;
    ~SocketLoopState();

    void submit(std::unique_ptr<HttpConnection> connection);
    void stop();
    void run();

   private:
    void begin(HttpConnection& connection);
    bool drive(HttpConnection& connection, short events);
    void receive(HttpConnection& connection);
    void respond(HttpConnection& connection);
    void close(HttpConnection& connection);
    void fail(HttpConnection& connection, polyglue::Status status);
    void wake();

    std::mutex lock;
    std::vector<std::unique_ptr<HttpConnection>> incoming;
    std::atomic<bool> stopping = false;
    int wakeRead = -1;
    int wakeWrite = -1;
};

}  // namespace sample::http

#endif
