#ifndef POLYGLUE_DATA_LOAN_HPP
#define POLYGLUE_DATA_LOAN_HPP

#include <polyglue/data.h>
#include <polyglue/service.h>

#include <cstdint>
#include <polyglue/status.hpp>

namespace polyglue::detail {

// Lends the bytes of a view a native caller passed to a managed implementation, as an owner the implementation reads or writes in place (section 12.4). The loan is revoked when it leaves scope, so the implementation can no longer reach the bytes after its call, even through an owner it derived.
class DataLoan {
   public:
    explicit DataLoan(abi::BytesView view) noexcept : storedStatus(open(const_cast<std::uint8_t*>(view.data), view.size, 0)) {}

    explicit DataLoan(abi::MutableBytesView view) noexcept : storedStatus(open(view.data, view.size, 1)) {}

    ~DataLoan() {
        if (storedStatus == Status::Ok) {
            polyglue_data_revoke(storedOwner, nullptr);
        }
    }

    DataLoan(const DataLoan&) = delete;
    DataLoan& operator=(const DataLoan&) = delete;

    Status status() const noexcept { return storedStatus; }
    abi::Token owner() const noexcept { return storedOwner; }

   private:
    // A read-only loan never writes through the pointer, and the runtime refuses every write to it.
    Status open(std::uint8_t* data, std::uint64_t size, std::uint8_t writable) noexcept {
        abi::Token scope{};
        const auto opened = static_cast<Status>(polyglue_runtime_context(&scope, nullptr));
        return opened == Status::Ok ? static_cast<Status>(polyglue_data_lend(scope, data, size, writable, &storedOwner, nullptr)) : opened;
    }

    abi::Token storedOwner{};
    Status storedStatus;
};

}  // namespace polyglue::detail

#endif
