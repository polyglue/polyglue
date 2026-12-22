#include <polyglue/abi.h>

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <latch>
#include <thread>

namespace polyglue::test {

class ConcurrentCloseTest {
   public:
    struct ProviderState {
        std::latch destroyStarted{1};
        std::latch destroyAllowed{1};
        std::atomic<unsigned> destructions{0};
    };

    struct NumberProvider {
        abi::AbiHeader header;
        abi::Status(POLYGLUE_CALL* read)(void*, std::uint32_t*);
    };

    static void require(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    static abi::Status POLYGLUE_CALL read(void* cookie, std::uint32_t* result) {
        const auto& state = *static_cast<ProviderState*>(cookie);
        *result = state.destructions.load(std::memory_order_relaxed);
        return Status::Ok;
    }

    static void POLYGLUE_CALL destroy(void* cookie) {
        auto& state = *static_cast<ProviderState*>(cookie);
        state.destroyStarted.count_down();
        state.destroyAllowed.wait();
        state.destructions.fetch_add(1, std::memory_order_relaxed);
    }
};

}  // namespace polyglue::test

using polyglue::test::ConcurrentCloseTest;

int main() {
    ConcurrentCloseTest::ProviderState state;
    polyglue::abi::Token context{};
    polyglue::abi::Token owner{};
    const ConcurrentCloseTest::NumberProvider table{{polyglue::abi::abiVersion, sizeof(ConcurrentCloseTest::NumberProvider)}, ConcurrentCloseTest::read};
    const polyglue::abi::ContractId contract{{11}};
    const polyglue::abi::ProviderDescriptor descriptor{{polyglue::abi::abiVersion, sizeof(polyglue::abi::ProviderDescriptor)}, contract, &table.header, &state, ConcurrentCloseTest::destroy};

    ConcurrentCloseTest::require(polyglue_context_open(nullptr, &context, nullptr) == polyglue::Status::Ok);
    ConcurrentCloseTest::require(polyglue_provider_create(context, &descriptor, &owner, nullptr) == polyglue::Status::Ok);

    std::latch entered{1};
    std::latch leaveAllowed{1};

    // clang-format off
    std::jthread caller([&] {
        polyglue::abi::ProviderCall call{};
        ConcurrentCloseTest::require(polyglue_provider_enter(owner, contract, sizeof(ConcurrentCloseTest::NumberProvider), &call, nullptr) == polyglue::Status::Ok);
        entered.count_down();
        leaveAllowed.wait();
        std::uint32_t result = 1;
        const auto* table = reinterpret_cast<const ConcurrentCloseTest::NumberProvider*>(call.table);
        ConcurrentCloseTest::require(table->read(call.cookie, &result) == polyglue::Status::Ok && result == 0);
        ConcurrentCloseTest::require(polyglue_provider_leave(call.pin, nullptr) == polyglue::Status::Ok);
    });
    // clang-format on

    entered.wait();
    ConcurrentCloseTest::require(polyglue_context_close(context, nullptr) == polyglue::Status::DrainPending);
    polyglue::abi::ProviderCall rejected{};
    ConcurrentCloseTest::require(polyglue_provider_enter(owner, contract, sizeof(ConcurrentCloseTest::NumberProvider), &rejected, nullptr) == polyglue::Status::ClosedContext && rejected.table == nullptr);
    polyglue::abi::Token unused{};
    ConcurrentCloseTest::require(polyglue_provider_retain(owner, &unused, nullptr) == polyglue::Status::ClosedContext);
    ConcurrentCloseTest::require(polyglue_provider_create(context, &descriptor, &unused, nullptr) == polyglue::Status::ClosedContext);
    ConcurrentCloseTest::require(polyglue_provider_release(owner, nullptr) == polyglue::Status::Ok);

    leaveAllowed.count_down();
    state.destroyStarted.wait();
    ConcurrentCloseTest::require(polyglue_context_release(context, nullptr) == polyglue::Status::DrainPending);
    state.destroyAllowed.count_down();
    caller.join();

    ConcurrentCloseTest::require(state.destructions.load(std::memory_order_relaxed) == 1);
    ConcurrentCloseTest::require(polyglue_context_close(context, nullptr) == polyglue::Status::Ok);
    ConcurrentCloseTest::require(polyglue_context_release(context, nullptr) == polyglue::Status::Ok);
}
