#ifndef POLYGLUE_LIMITS_HPP
#define POLYGLUE_LIMITS_HPP

#include <cstddef>
#include <cstdint>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>

namespace polyglue::detail {

// Counts what one call converts, so a wrong or hostile size fails before memory is reserved for it, and a list that holds itself fails before the stack ends.
class Limits {
   public:
    static constexpr std::uint64_t maximumValue = std::uint64_t{64} << 20;
    static constexpr std::uint64_t maximumCall = std::uint64_t{256} << 20;
    static constexpr std::uint64_t maximumItems = std::uint64_t{1} << 20;
    static constexpr std::uint32_t maximumDepth = 256;

    // One record or variant inside another one, while its members convert.
    class Nesting {
       public:
        explicit Nesting(Limits& limits) : storedLimits(limits) {
            require(limits.storedDepth < maximumDepth);
            ++limits.storedDepth;
        }

        Nesting(const Nesting&) = delete;
        Nesting& operator=(const Nesting&) = delete;
        ~Nesting() { --storedLimits.storedDepth; }

       private:
        Limits& storedLimits;
    };

    // The bytes of one text or block of bytes.
    void bytes(std::uint64_t size) {
        require(size <= maximumValue && size <= maximumCall - storedBytes);
        storedBytes += size;
    }

    // A list of numbers is one block, so only its size counts.
    void numbers(std::uint64_t count, std::size_t size) {
        require(count <= maximumValue / size);
        bytes(count * size);
    }

    // The items of one list, set or map.
    void items(std::uint64_t count, std::size_t size) {
        require(count <= maximumItems && count * size <= maximumCall - storedBytes);
        storedBytes += count * size;
    }

    std::uint64_t total() const noexcept { return storedBytes; }

   private:
    static void require(bool condition) {
        if (!condition) {
            throw RuntimeError(Status::ResourceExhausted);
        }
    }

    std::uint64_t storedBytes = 0;
    std::uint32_t storedDepth = 0;
};

}  // namespace polyglue::detail

#endif
