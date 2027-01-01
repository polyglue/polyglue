#ifndef SAMPLE_HTTP_HTTP_CONNECTION_HPP
#define SAMPLE_HTTP_HTTP_CONNECTION_HPP

#include <chrono>
#include <cstddef>
#include <http/HttpExchange.hpp>
#include <memory>
#include <polyglue/async.hpp>
#include <string>
#include <utility>

#include "response-parser.hpp"
#include "url-target.hpp"

namespace sample::http {

// One request on its own socket. The socket loop drives it through connect, send and receive and settles its completion exactly once.
class HttpConnection {
   public:
    using Result = polyglue::Completion<std::shared_ptr<HttpExchange>>;

    enum class Phase { Start,
                       Connect,
                       Send,
                       Receive };

    HttpConnection(UrlTarget target, std::string request, std::chrono::steady_clock::time_point deadline, std::size_t budget, Result completion) : target(std::move(target)), request(std::move(request)), deadline(deadline), parser(budget), completion(std::move(completion)) {}

    UrlTarget target;
    std::string request;
    std::chrono::steady_clock::time_point deadline;
    ResponseParser parser;
    Result completion;
    Phase phase = Phase::Start;
    int socket = -1;
    std::size_t sent = 0;
    bool done = false;
};

}  // namespace sample::http

#endif
