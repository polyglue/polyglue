#ifndef CONFORMANCE_PAIRS_NATIVE_C_HPP
#define CONFORMANCE_PAIRS_NATIVE_C_HPP

#include <pairs/roster.h>

#include <array>
#include <cstddef>
#include <polyglue/status.hpp>
#include <stdexcept>
#include <string>

#include "../c/c-host.h"

namespace conformance::pairs {

// Adds the partners of C to the roster and runs its consumers, all through the C ABI.
class NativeC {
   public:
    static bool run(const std::string& action, const std::string& other) {
        if (action == "join") {
            join(other);
        } else if (action == "verify") {
            verify(other);
        } else if (action == "attach") {
            attach();
        } else if (action == "detach") {
            detach();
        } else if (action == "meet") {
            meet(other);
        } else if (action == "miss") {
            miss(other);
        } else {
            throw std::invalid_argument("C has no action " + action);
        }

        return true;
    }

   private:
    using Create = polyglue_status (*)(polyglue_token*);
    using Join = polyglue_status (*)(polyglue_bytes_view, polyglue_token, polyglue_error_details**);
    using Find = polyglue_status (*)(polyglue_bytes_view, polyglue_token*, polyglue_error_details**);
    using Verify = polyglue_status (*)(polyglue_token, const char*, char*, std::size_t);

    static void join(const std::string& host) {
        join(host, c_host_partner, pairs_roster_join);
        join(host, c_host_stamp_partner, pairs_roster_join_stamps);
        join(host, c_host_model_partner, pairs_roster_join_models);
        join(host, c_host_object_partner, pairs_roster_join_objects);
        join(host, c_host_flow_partner, pairs_roster_join_flows);
        join(host, c_host_buffer_partner, pairs_roster_join_buffers);
        join(host, c_host_slot_partner, pairs_roster_join_slots);
        join(host, c_host_travel_partner, pairs_roster_join_travels);
    }

    static void verify(const std::string& provider) {
        verify(provider, pairs_roster_find, c_host_verify);
        verify(provider, pairs_roster_find_stamps, c_host_verify_stamps);
        verify(provider, pairs_roster_find_models, c_host_verify_models);
        verify(provider, pairs_roster_find_objects, c_host_verify_objects);
        verify(provider, pairs_roster_find_flows, c_host_verify_flows);
        verify(provider, pairs_roster_find_buffers, c_host_verify_buffers);
        verify(provider, pairs_roster_find_slots, c_host_verify_slots);
        verify(provider, pairs_roster_find_travels, c_host_verify_travels);
    }

    static void attach() { expect(c_host_attach(), "C could not attach"); }

    static void detach() { expect(c_host_detach(), "C could not detach"); }

    static void join(const std::string& host, Create create, Join join) {
        polyglue_token partner{};
        auto status = create(&partner);

        if (status == polyglue::Status::Ok) {
            status = join(polyglue_text(host.c_str()), partner, nullptr);
            polyglue_provider_release(partner, nullptr);
        }

        if (status != polyglue::Status::Ok) {
            throw std::runtime_error("A partner of C could not join");
        }
    }

    static void verify(const std::string& provider, Find find, Verify verify) {
        polyglue_token partner{};
        std::array<char, 256> message{};
        auto status = find(polyglue_text(provider.c_str()), &partner, nullptr);

        if (status == polyglue::Status::Ok) {
            status = verify(partner, provider.c_str(), message.data(), message.size());
            polyglue_provider_release(partner, nullptr);
        }

        if (status != polyglue::Status::Ok) {
            const std::string failure = message.data();
            throw std::runtime_error(failure.empty() ? "A call from c to " + provider + " ended with " + polyglue_status_name(status) : failure);
        }
    }

    static void meet(const std::string& provider) { expect(c_host_meet_clerk(provider.c_str()), "The clerk of " + provider + " did not answer c"); }

    static void miss(const std::string& provider) {
        std::array<char, 256> message{};
        const auto status = c_host_miss_clerk(provider.c_str(), message.data(), message.size());
        expect(status, message.data());
    }

    static void expect(polyglue_status status, const std::string& message) {
        if (status != polyglue::Status::Ok) {
            throw std::runtime_error(message);
        }
    }
};

}  // namespace conformance::pairs

#endif
