#ifndef CONFORMANCE_PAIRS_NATIVE_C_HPP
#define CONFORMANCE_PAIRS_NATIVE_C_HPP

#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>

#include "../c/c-host.h"
#include "pairs.hpp"

namespace conformance::pairs {

// Adds the partners of C to the roster and runs its consumers, all through the C ABI.
class NativeC {
   public:
    using Create = polyglue_status (*)(polyglue_token*);
    using Join = polyglue_status (*)(polyglue_bytes_view, polyglue_token, polyglue_error_details**);
    using Find = polyglue_status (*)(polyglue_bytes_view, polyglue_token*, polyglue_error_details**);
    using Verify = polyglue_status (*)(polyglue_token, const char*, char*, std::size_t);

    static void join(Create create, Join join) {
        polyglue_token partner{};
        auto status = create(&partner);

        if (status == polyglue::Status::Ok) {
            status = join(polyglue_error_text("c"), partner, nullptr);
            polyglue_provider_release(partner, nullptr);
        }

        if (status != polyglue::Status::Ok) {
            throw std::runtime_error("A partner of C could not join");
        }
    }

    static void verify(const std::string& provider, Find find, Verify verify) {
        polyglue_token partner{};
        std::array<char, 256> message{};
        auto status = find(polyglue_error_text(provider.c_str()), &partner, nullptr);

        if (status == polyglue::Status::Ok) {
            status = verify(partner, provider.c_str(), message.data(), message.size());
            polyglue_provider_release(partner, nullptr);
        }

        if (status != polyglue::Status::Ok) {
            const std::string failure = message.data();
            throw std::runtime_error(failure.empty() ? "A call from c to " + provider + " ended with " + polyglue_status_name(status) : failure);
        }
    }
};

}  // namespace conformance::pairs

#endif
