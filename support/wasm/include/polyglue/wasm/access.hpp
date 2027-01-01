#ifndef POLYGLUE_WASM_ACCESS_HPP
#define POLYGLUE_WASM_ACCESS_HPP

#include <polyglue/data.h>
#include <polyglue/wire.h>

#include <cstdint>

namespace polyglue::wasm {

// Opens shared bytes for the page while one of its functions runs.
class Access {
   public:
    static abi::Status open(abi::Token data, bool writable, const abi::WireHost* host, std::uint32_t key, abi::ErrorDetails** details) noexcept;

   private:
    static abi::Status POLYGLUE_CALL read(void* cookie, abi::BytesView view) noexcept;
    static abi::Status POLYGLUE_CALL write(void* cookie, abi::MutableBytesView view) noexcept;

    const abi::WireHost* host;
    std::uint32_t key;
};

}  // namespace polyglue::wasm

#endif
