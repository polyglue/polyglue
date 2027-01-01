#ifndef CONFORMANCE_PAIRS_CPP_TRACKED_DATA_HPP
#define CONFORMANCE_PAIRS_CPP_TRACKED_DATA_HPP

#include <polyglue/data.h>
#include <polyglue/service.h>

#include <atomic>
#include <cstdint>
#include <polyglue/data-ref-abi.hpp>
#include <polyglue/status-guard.hpp>
#include <stdexcept>

namespace conformance::pairs {

// Bytes whose memory belongs to this class, which counts each one that the runtime frees.
class CppTrackedData {
   public:
    static polyglue::DataRef create() {
        polyglue_token context{};
        polyglue_token owner{};
        auto* const memory = new std::uint8_t[16]{};

        if (polyglue_runtime_context(&context, nullptr) != polyglue::Status::Ok || polyglue_data_adopt(context, memory, 16, release, nullptr, &owner, nullptr) != polyglue::Status::Ok) {
            delete[] memory;
            throw std::runtime_error("The tracked bytes could not be shared");
        }

        auto data = polyglue::detail::DataRefAbi::retain(owner);
        polyglue_data_release(owner, nullptr);
        return data;
    }

    static std::int32_t freed() { return count; }

   private:
    static void POLYGLUE_CALL release(void*, std::uint8_t* data, std::uint64_t) noexcept {
        delete[] data;
        ++count;
    }

    static inline std::atomic<std::int32_t> count = 0;
};

}  // namespace conformance::pairs

#endif
