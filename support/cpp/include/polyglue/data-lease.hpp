#ifndef POLYGLUE_DATA_LEASE_HPP
#define POLYGLUE_DATA_LEASE_HPP

#include <polyglue/data.h>

namespace polyglue::detail {

// A managed caller lends a view of storage it owns as the owner token, so the generated glue opens the runtime's scoped lease and makes the native call inside it (section 12.4). The lease ends on every return path.
class DataLease {
   public:
    template <typename Call>
    static Status read(abi::Token owner, Call&& call) noexcept {
        State<Call> state{&call, Status::Ok};
        const auto leased = static_cast<Status>(polyglue_data_read(owner, DataLease::enterRead<Call>, &state, nullptr));
        return leased == Status::Ok ? state.status : leased;
    }

    template <typename Call>
    static Status write(abi::Token owner, Call&& call) noexcept {
        State<Call> state{&call, Status::Ok};
        const auto leased = static_cast<Status>(polyglue_data_write(owner, DataLease::enterWrite<Call>, &state, nullptr));
        return leased == Status::Ok ? state.status : leased;
    }

   private:
    template <typename Call>
    struct State {
        Call* call;
        Status status;
    };

    template <typename Call>
    static abi::Status POLYGLUE_CALL enterRead(void* cookie, abi::BytesView view) {
        auto& state = *static_cast<State<Call>*>(cookie);
        state.status = static_cast<Status>((*state.call)(view));
        return Status::Ok;
    }

    template <typename Call>
    static abi::Status POLYGLUE_CALL enterWrite(void* cookie, abi::MutableBytesView view) {
        auto& state = *static_cast<State<Call>*>(cookie);
        state.status = static_cast<Status>((*state.call)(view));
        return Status::Ok;
    }
};

}  // namespace polyglue::detail

#endif
