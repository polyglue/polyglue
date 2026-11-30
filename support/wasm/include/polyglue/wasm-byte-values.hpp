#ifndef POLYGLUE_WASM_BYTE_VALUES_HPP
#define POLYGLUE_WASM_BYTE_VALUES_HPP

#include <polyglue/byte-values.hpp>

#include <cstdint>
#include <memory>

namespace polyglue::wasm {

class ByteValueScope {
   public:
    ByteValueScope(const ByteValues* input, ByteValues* output) noexcept;
    ~ByteValueScope();

    ByteValueScope(const ByteValueScope&) = delete;
    ByteValueScope& operator=(const ByteValueScope&) = delete;

    bool ready() const noexcept { return stored_ready; }
    std::uint32_t input() const noexcept { return stored_input; }
    std::uint32_t output() const noexcept { return stored_output; }

    static std::uint32_t create(std::uint32_t count) noexcept;
    static polyglue_status release(std::uint32_t handle) noexcept;
    static std::shared_ptr<ByteValues> owning(std::uint32_t handle) noexcept;
    static const ByteValues* readable(std::uint32_t handle) noexcept;
    static ByteValues* writable(std::uint32_t handle) noexcept;

   private:
    std::uint32_t stored_input;
    std::uint32_t stored_output;
    bool stored_ready;
};

}  // namespace polyglue::wasm

#endif
