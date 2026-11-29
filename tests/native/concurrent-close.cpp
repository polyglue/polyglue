#include <polyglue/abi.h>

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <latch>
#include <polyglue/provider-pin.hpp>
#include <thread>

namespace {

struct ProviderState {
    std::latch destroy_started{1};
    std::latch destroy_allowed{1};
    std::atomic<unsigned> destructions{0};
};

struct NumberProvider {
    pg_abi_header header;
    pg_status(PG_CALL* read)(void*, std::uint32_t*);
};

void require(bool condition) {
    if (!condition) {
        std::abort();
    }
}

extern "C" pg_status PG_CALL read(void* cookie, std::uint32_t* result) {
    const auto& state = *static_cast<ProviderState*>(cookie);
    *result = state.destructions.load(std::memory_order_relaxed);
    return PG_OK;
}

extern "C" void PG_CALL destroy(void* cookie) {
    auto& state = *static_cast<ProviderState*>(cookie);
    state.destroy_started.count_down();
    state.destroy_allowed.wait();
    state.destructions.fetch_add(1, std::memory_order_relaxed);
}

}  // namespace

int main() {
    ProviderState state;
    pg_token context{};
    pg_token owner{};
    const NumberProvider table{{PG_ABI_VERSION, sizeof(NumberProvider)}, read};
    const pg_contract_id contract{{11}};
    const pg_provider_descriptor descriptor{{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, contract, &table.header, &state, destroy};

    require(pg_context_open(&context) == PG_OK);
    require(pg_provider_create(context, &descriptor, &owner) == PG_OK);

    std::latch entered{1};
    std::latch leave_allowed{1};

    // clang-format off
    std::jthread caller([&] {
        polyglue::ProviderPin<NumberProvider> call(owner, contract);
        require(call.status() == PG_OK);
        entered.count_down();
        leave_allowed.wait();
        std::uint32_t result = 1;
        require(call.table()->read(call.cookie(), &result) == PG_OK && result == 0);
    });
    // clang-format on

    entered.wait();
    require(pg_context_close(context) == PG_DRAIN_PENDING);
    const polyglue::ProviderPin<NumberProvider> rejected(owner, contract);
    require(rejected.status() == PG_CLOSED_CONTEXT && rejected.table() == nullptr);
    pg_token unused{};
    require(pg_provider_retain(owner, &unused) == PG_CLOSED_CONTEXT);
    require(pg_provider_create(context, &descriptor, &unused) == PG_CLOSED_CONTEXT);
    require(pg_provider_release(owner) == PG_OK);

    leave_allowed.count_down();
    state.destroy_started.wait();
    require(pg_context_release(context) == PG_DRAIN_PENDING);
    state.destroy_allowed.count_down();
    caller.join();

    require(state.destructions.load(std::memory_order_relaxed) == 1);
    require(pg_context_close(context) == PG_OK);
    require(pg_context_release(context) == PG_OK);
}
