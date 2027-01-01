#ifndef POLYGLUE_WASM_SIGNAL_HPP
#define POLYGLUE_WASM_SIGNAL_HPP

#include <polyglue/abi.h>
#include <polyglue/notification.h>
#include <polyglue/wire.h>

#include <cstdint>

namespace polyglue::wasm {

// Tells the page once that what it waits for is there, or that the runtime dropped the watch.
class Signal {
   public:
    Signal(const abi::WireHost* host, std::uint32_t key) noexcept : storedHost(host), storedKey(key) {}
    Signal(const Signal&) = delete;
    Signal& operator=(const Signal&) = delete;

    abi::Notification notification() noexcept { return {this, Signal::notify, Signal::destroy}; }

   private:
    static void POLYGLUE_CALL notify(void* data) noexcept { static_cast<Signal*>(data)->storedReady = true; }
    static void POLYGLUE_CALL destroy(void* data) noexcept;

    const abi::WireHost* storedHost;
    std::uint32_t storedKey;
    bool storedReady = false;
};

}  // namespace polyglue::wasm

#endif
