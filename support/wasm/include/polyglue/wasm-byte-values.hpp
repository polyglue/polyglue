#ifndef POLYGLUE_WASM_BYTE_VALUES_HPP
#define POLYGLUE_WASM_BYTE_VALUES_HPP

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <polyglue/byte-values.hpp>

namespace polyglue::wasm {

class ByteValueScope {
   public:
    ByteValueScope(const detail::ByteValues* input, detail::ByteValues* output) noexcept;
    ~ByteValueScope();

    ByteValueScope(const ByteValueScope&) = delete;
    ByteValueScope& operator=(const ByteValueScope&) = delete;

    bool ready() const noexcept { return storedReady; }
    std::uint32_t input() const noexcept { return storedInput; }
    std::uint32_t output() const noexcept { return storedOutput; }

    static std::uint32_t create(std::uint32_t count) noexcept;
    static polyglue_status release(std::uint32_t handle) noexcept;
    static std::shared_ptr<detail::ByteValues> owning(std::uint32_t handle) noexcept;
    static const detail::ByteValues* readable(std::uint32_t handle) noexcept;
    static detail::ByteValues* writable(std::uint32_t handle) noexcept;

   private:
    struct Entry {
        const detail::ByteValues* readable;
        detail::ByteValues* writable;
        std::shared_ptr<detail::ByteValues> owned;
    };

    static std::unordered_map<std::uint32_t, Entry> slots;
    static std::uint64_t nextHandle;

    static std::uint32_t publish(Entry entry) noexcept;
    static std::uint32_t lend(const detail::ByteValues* data, detail::ByteValues* writable) noexcept;

    std::uint32_t storedInput;
    std::uint32_t storedOutput;
    bool storedReady;
};

}  // namespace polyglue::wasm

#endif
