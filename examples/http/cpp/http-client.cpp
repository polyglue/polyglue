#include <memory>
#include <polyglue/runtime-error.hpp>

#include "cpp-http-client.hpp"

namespace sample::http {

std::shared_ptr<HttpClient> HttpClient::create(std::chrono::nanoseconds deadline) {
    if (deadline <= std::chrono::nanoseconds::zero()) {
        throw polyglue::RuntimeError(polyglue::Status::InvalidArgument);
    }

    return std::make_shared<CppHttpClient>(deadline);
}

}  // namespace sample::http
