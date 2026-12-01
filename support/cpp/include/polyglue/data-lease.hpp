#ifndef POLYGLUE_DATA_LEASE_HPP
#define POLYGLUE_DATA_LEASE_HPP

#include <polyglue/data.h>

namespace polyglue::detail {

// A managed caller lends a view of storage it owns as the owner token, so the generated glue opens the runtime's scoped lease and makes the native call inside it (section 12.4). The lease ends on every return path.
class DataLease {
   public:
    template <typename Call>
    static polyglue_status read(polyglue_token owner, Call&& call) noexcept {
        State<Call> state{&call, POLYGLUE_OK};
        const auto leased = polyglue_data_read(owner, DataLease::enterRead<Call>, &state);
        return leased == POLYGLUE_OK ? state.status : leased;
    }

    template <typename Call>
    static polyglue_status write(polyglue_token owner, Call&& call) noexcept {
        State<Call> state{&call, POLYGLUE_OK};
        const auto leased = polyglue_data_write(owner, DataLease::enterWrite<Call>, &state);
        return leased == POLYGLUE_OK ? state.status : leased;
    }

   private:
    template <typename Call>
    struct State {
        Call* call;
        polyglue_status status;
    };

    template <typename Call>
    static polyglue_status POLYGLUE_CALL enterRead(void* cookie, polyglue_bytes_view view) {
        auto& state = *static_cast<State<Call>*>(cookie);
        state.status = (*state.call)(view);
        return POLYGLUE_OK;
    }

    template <typename Call>
    static polyglue_status POLYGLUE_CALL enterWrite(void* cookie, polyglue_mutable_bytes_view view) {
        auto& state = *static_cast<State<Call>*>(cookie);
        state.status = (*state.call)(view);
        return POLYGLUE_OK;
    }
};

}  // namespace polyglue::detail

#endif
