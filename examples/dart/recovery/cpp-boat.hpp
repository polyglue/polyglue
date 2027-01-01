#pragma once

#include <atomic>
#include <cstdint>
#include <harbor/Boat.hpp>
#include <string>

namespace harbor {

// Counts itself for as long as any language holds it.
class CppBoat final : public Boat {
   public:
    CppBoat() {
        ++count;
    }

    CppBoat(const CppBoat&) = delete;
    CppBoat& operator=(const CppBoat&) = delete;

    ~CppBoat() override {
        --count;
    }

    std::string name() override {
        return "boat";
    }

    static std::int32_t afloat() {
        return count;
    }

   private:
    static inline std::atomic<std::int32_t> count{0};
};

}  // namespace harbor
