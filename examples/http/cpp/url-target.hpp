#ifndef SAMPLE_HTTP_URL_TARGET_HPP
#define SAMPLE_HTTP_URL_TARGET_HPP

#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

namespace sample::http {

// The host, port and path of a plain http:// URL. The transport speaks HTTP/1.1 without TLS, so any other scheme is rejected.
class UrlTarget {
   public:
    std::string host;
    std::uint16_t port = 80;
    std::string path = "/";

    static bool parse(std::string_view url, UrlTarget& target) {
        constexpr std::string_view scheme = "http://";

        if (!url.starts_with(scheme)) {
            return false;
        }

        auto rest = url.substr(scheme.size());
        const auto slash = rest.find('/');
        const auto authority = rest.substr(0, slash);
        target.path = slash == std::string_view::npos ? "/" : std::string(rest.substr(slash));
        const auto colon = authority.rfind(':');
        target.host = std::string(authority.substr(0, colon));

        if (target.host.empty()) {
            return false;
        }

        if (colon == std::string_view::npos) {
            return true;
        }

        const auto digits = authority.substr(colon + 1);
        const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), target.port);
        return parsed.ec == std::errc{} && parsed.ptr == digits.data() + digits.size() && target.port != 0;
    }
};

}  // namespace sample::http

#endif
