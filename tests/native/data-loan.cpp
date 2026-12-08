#include <polyglue/data.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <thread>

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
};

}  // namespace polyglue::test

using polyglue::test::DataLoanTest;

int main() {
    polyglue::abi::Token context{};
    polyglue::abi::Token lent{};
    polyglue::abi::Token derived{};
    std::array<std::uint8_t, 2> bytes{4, 2};
    DataLoanTest::check(polyglue_context_open(nullptr, &context) == polyglue::Status::Ok);
    DataLoanTest::check(polyglue_data_lend(context, bytes.data(), bytes.size(), 0, &lent) == polyglue::Status::Ok);
    DataLoanTest::check(polyglue_data_retain(lent, &derived) == polyglue::Status::Ok);

    polyglue::test::CallbackGate gate;
    std::atomic<bool> revoked{false};
    // clang-format off
    std::thread reader([&] {
        DataLoanTest::check(polyglue_data_read(derived, DataLoanTest::hold, &gate) == polyglue::Status::Ok);
    });
    gate.waitUntilEntered();
    std::thread revoker([&] {
        DataLoanTest::check(polyglue_data_revoke(lent) == polyglue::Status::Ok);
        revoked.store(true);
    });
    // clang-format on

    while (polyglue_data_read(derived, DataLoanTest::skip, nullptr) != polyglue::Status::StaleHandle) {
        std::this_thread::yield();
    }

    DataLoanTest::check(!revoked.load());
    gate.allowReturn();
    reader.join();
    revoker.join();
    DataLoanTest::check(revoked.load());
    DataLoanTest::check(polyglue_data_release(derived) == polyglue::Status::Ok);
    DataLoanTest::check(polyglue_context_close(context) == polyglue::Status::Ok && polyglue_context_release(context) == polyglue::Status::Ok);
}
