#ifndef POLYGLUE_WASM_BYTE_VALUES_HPP
#define POLYGLUE_WASM_BYTE_VALUES_HPP

#include <cstdint>
#include <memory>
#include <polyglue/byte-values.hpp>

namespace polyglue::wasm {

class ByteValueScope {
   public:
    ByteValueScope(const ByteValues* input, ByteValues* output) noexcept;
    ~ByteValueScope();

    ByteValueScope(const ByteValueScope&) = delete;
    ByteValueScope& operator=(const ByteValueScope&) = delete;

    bool ready() const noexcept { return storedReady; }
    std::uint32_t input() const noexcept { return storedInput; }
    std::uint32_t output() const noexcept { return storedOutput; }

    static std::uint32_t create(std::uint32_t count) noexcept;
    static polyglue_status release(std::uint32_t handle) noexcept;
    static std::shared_ptr<ByteValues> owning(std::uint32_t handle) noexcept;
    static const ByteValues* readable(std::uint32_t handle) noexcept;
    static ByteValues* writable(std::uint32_t handle) noexcept;

   private:
    std::uint32_t storedInput;
    std::uint32_t storedOutput;
    bool storedReady;
};

}  // namespace polyglue::wasm

#endif
