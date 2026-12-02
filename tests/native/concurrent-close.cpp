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
        polyglue_abi_header header;
        polyglue_status(POLYGLUE_CALL* read)(void*, std::uint32_t*);
    };

    static void require(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    static polyglue_status POLYGLUE_CALL read(void* cookie, std::uint32_t* result) {
        const auto& state = *static_cast<ProviderState*>(cookie);
        *result = state.destructions.load(std::memory_order_relaxed);
        return POLYGLUE_OK;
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
    polyglue_token context{};
    polyglue_token owner{};
    const ConcurrentCloseTest::NumberProvider table{{POLYGLUE_ABI_VERSION, sizeof(ConcurrentCloseTest::NumberProvider)}, ConcurrentCloseTest::read};
    const polyglue_contract_id contract{{11}};
    const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table.header, &state, ConcurrentCloseTest::destroy};

    ConcurrentCloseTest::require(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
    ConcurrentCloseTest::require(polyglue_provider_create(context, &descriptor, &owner) == POLYGLUE_OK);

    std::latch entered{1};
    std::latch leaveAllowed{1};

    // clang-format off
    std::jthread caller([&] {
        polyglue_provider_call call{};
        ConcurrentCloseTest::require(polyglue_provider_enter(owner, contract, sizeof(ConcurrentCloseTest::NumberProvider), &call, nullptr) == POLYGLUE_OK);
        entered.count_down();
        leaveAllowed.wait();
        std::uint32_t result = 1;
        const auto* table = reinterpret_cast<const ConcurrentCloseTest::NumberProvider*>(call.table);
        ConcurrentCloseTest::require(table->read(call.cookie, &result) == POLYGLUE_OK && result == 0);
        ConcurrentCloseTest::require(polyglue_provider_leave(call.pin) == POLYGLUE_OK);
    });
    // clang-format on

    entered.wait();
    ConcurrentCloseTest::require(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    polyglue_provider_call rejected{};
    ConcurrentCloseTest::require(polyglue_provider_enter(owner, contract, sizeof(ConcurrentCloseTest::NumberProvider), &rejected, nullptr) == POLYGLUE_CLOSED_CONTEXT && rejected.table == nullptr);
    polyglue_token unused{};
    ConcurrentCloseTest::require(polyglue_provider_retain(owner, &unused) == POLYGLUE_CLOSED_CONTEXT);
    ConcurrentCloseTest::require(polyglue_provider_create(context, &descriptor, &unused) == POLYGLUE_CLOSED_CONTEXT);
    ConcurrentCloseTest::require(polyglue_provider_release(owner) == POLYGLUE_OK);

    leaveAllowed.count_down();
    state.destroyStarted.wait();
    ConcurrentCloseTest::require(polyglue_context_release(context) == POLYGLUE_DRAIN_PENDING);
    state.destroyAllowed.count_down();
    caller.join();

    ConcurrentCloseTest::require(state.destructions.load(std::memory_order_relaxed) == 1);
    ConcurrentCloseTest::require(polyglue_context_close(context) == POLYGLUE_OK);
    ConcurrentCloseTest::require(polyglue_context_release(context) == POLYGLUE_OK);
}
