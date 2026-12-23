#include <polyglue/data.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <thread>
#include <utility>

#include "callback-gate.hpp"

namespace polyglue::test {

// Revoking a loan waits for a read already in progress on another thread, and refuses every new one at once (section 12.4).
class DataLoanTest {
   public:
    static void check(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    static abi::Status POLYGLUE_CALL hold(void* cookie, abi::BytesView view) {
        auto& gate = *static_cast<CallbackGate*>(cookie);
        gate.holdCallback();
        check(view.size == 2 && view.data[0] == 4 && view.data[1] == 2);
        return Status::Ok;
    }

    static abi::Status POLYGLUE_CALL skip(void*, abi::BytesView) { return Status::Ok; }

    struct Loan {
        abi::Token lent{};
        abi::Token other{};
    };

    // A revoke cannot wait for the access it runs in, also through a derived owner and a nested read of other bytes.
    static abi::Status POLYGLUE_CALL revokeInside(void* cookie, abi::BytesView) {
        auto& loan = *static_cast<Loan*>(cookie);
        check(polyglue_data_revoke(loan.lent, nullptr) == Status::ReentrantWait);

        if (loan.other.ticket != 0) {
            const auto other = std::exchange(loan.other, {});
            check(polyglue_data_read(other, revokeInside, &loan, nullptr) == Status::Ok);
        }

        check(polyglue_data_revoke(loan.lent, nullptr) == Status::ReentrantWait);
        return Status::Ok;
    }

    static void verifyRevokeInsideItsOwnRead(abi::Token context) {
        std::array<std::uint8_t, 2> bytes{4, 2};
        Loan loan;
        abi::Token derived{};
        abi::Token copy{};
        check(polyglue_data_lend(context, bytes.data(), bytes.size(), 0, &loan.lent, nullptr) == Status::Ok);
        check(polyglue_data_retain(loan.lent, &derived, nullptr) == Status::Ok);
        check(polyglue_data_copy(context, {bytes.data(), bytes.size()}, &copy, nullptr) == Status::Ok);
        loan.other = copy;
        check(polyglue_data_read(derived, revokeInside, &loan, nullptr) == Status::Ok);
        check(polyglue_data_read(derived, skip, nullptr, nullptr) == Status::Ok);
        check(polyglue_data_revoke(loan.lent, nullptr) == Status::Ok && polyglue_data_read(derived, skip, nullptr, nullptr) == Status::StaleHandle);
        check(polyglue_data_release(derived, nullptr) == Status::Ok && polyglue_data_release(copy, nullptr) == Status::Ok);
    }
};

}  // namespace polyglue::test

using polyglue::test::DataLoanTest;

int main() {
    polyglue::abi::Token context{};
    polyglue::abi::Token lent{};
    polyglue::abi::Token derived{};
    std::array<std::uint8_t, 2> bytes{4, 2};
    DataLoanTest::check(polyglue_context_open(nullptr, &context, nullptr) == polyglue::Status::Ok);
    DataLoanTest::check(polyglue_data_lend(context, bytes.data(), bytes.size(), 0, &lent, nullptr) == polyglue::Status::Ok);
    DataLoanTest::check(polyglue_data_retain(lent, &derived, nullptr) == polyglue::Status::Ok);

    polyglue::test::CallbackGate gate;
    std::atomic<bool> revoked{false};
    // clang-format off
    std::thread reader([&] {
        DataLoanTest::check(polyglue_data_read(derived, DataLoanTest::hold, &gate, nullptr) == polyglue::Status::Ok);
    });
    gate.waitUntilEntered();
    std::thread revoker([&] {
        DataLoanTest::check(polyglue_data_revoke(lent, nullptr) == polyglue::Status::Ok);
        revoked.store(true);
    });
    // clang-format on

    while (polyglue_data_read(derived, DataLoanTest::skip, nullptr, nullptr) != polyglue::Status::StaleHandle) {
        std::this_thread::yield();
    }

    DataLoanTest::check(!revoked.load());
    gate.allowReturn();
    reader.join();
    revoker.join();
    DataLoanTest::check(revoked.load());
    DataLoanTest::check(polyglue_data_release(derived, nullptr) == polyglue::Status::Ok);
    DataLoanTest::verifyRevokeInsideItsOwnRead(context);
    DataLoanTest::check(polyglue_context_close(context, nullptr) == polyglue::Status::Ok && polyglue_context_release(context, nullptr) == polyglue::Status::Ok);
}
