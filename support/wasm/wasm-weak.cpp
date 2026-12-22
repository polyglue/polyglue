#include <emscripten.h>
#include <polyglue/abi.h>

#include <array>
#include <cstdint>
#include <polyglue/wasm-values.hpp>

namespace wasm = polyglue::wasm;

// The weak references JavaScript holds as PolyGlueWeakRef. Each one owns a weak ticket in the process runtime, which names an implementation without keeping it alive.

// A weak ticket for the implementation a provider owner names, written into the output words.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_weak_weaken(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t output) {
    polyglue::abi::Token weak{};

    if (!wasm::Values::valid(output, sizeof(polyglue::abi::Token))) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_provider_weaken({{originLow, originHigh}, context, ticket}, &weak, nullptr);

    if (status == polyglue::Status::Ok) {
        wasm::Values::writeToken(output, weak);
    }

    return status;
}

// A new owner of the implementation while it lives, followed by a word that is 1 when it was present and 0 after its last owner has gone.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_weak_upgrade(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t output) {
    polyglue::abi::Token owner{};
    std::uint32_t present = 0;

    if (!wasm::Values::valid(output, sizeof(polyglue::abi::Token) + sizeof(std::uint64_t))) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_weak_upgrade({{originLow, originHigh}, context, ticket}, &owner, &present, nullptr);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    wasm::Values::writeToken(output, owner);
    wasm::Values::write(output + sizeof(polyglue::abi::Token), std::array<std::uint64_t, 1>{present});
    return status;
}

// A new weak ticket for the same implementation, so a JavaScript implementation keeps one its caller lent, or hands one to its caller.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_weak_retain(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t output) {
    polyglue::abi::Token retained{};

    if (!wasm::Values::valid(output, sizeof(polyglue::abi::Token))) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_weak_retain({{originLow, originHigh}, context, ticket}, &retained, nullptr);

    if (status == polyglue::Status::Ok) {
        wasm::Values::writeToken(output, retained);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_weak_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_weak_release({{originLow, originHigh}, context, ticket}, nullptr);
}
