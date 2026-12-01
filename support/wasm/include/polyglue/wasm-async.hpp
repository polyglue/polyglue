#ifndef POLYGLUE_WASM_ASYNC_HPP
#define POLYGLUE_WASM_ASYNC_HPP

#include <polyglue/async.h>

#include <cstdint>
#include <polyglue/wasm-values.hpp>

namespace polyglue::wasm {

// Settles the JavaScript promise of one async call when its operation becomes terminal. The readiness signal runs as the native notification retires, and JavaScript takes the result in a microtask.
class AsyncWatch {
   public:
    explicit AsyncWatch(std::uint32_t key) noexcept : storedKey(key) {}

    // Publishes the operation token to JavaScript and watches it. A failed watch releases the operation, so JavaScript never owns an unwatched one.
    static polyglue_status start(polyglue_token operation, std::uint32_t pending, std::uint32_t key) noexcept;

    static void POLYGLUE_CALL notify(void*) noexcept {}

    static void POLYGLUE_CALL destroy(void* data) noexcept;

   private:
    std::uint32_t storedKey;
};

}  // namespace polyglue::wasm

#endif
