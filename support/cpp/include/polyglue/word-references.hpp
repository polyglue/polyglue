#ifndef POLYGLUE_WORD_REFERENCES_HPP
#define POLYGLUE_WORD_REFERENCES_HPP

#include <polyglue/abi.h>

#include <cstdint>

namespace polyglue::detail {

// Releases an owner token or a weak ticket that crossed the boundary as four words. An empty token was never written, so it holds nothing to release.
class WordReferences {
   public:
    static void release(std::uint64_t origin0, std::uint64_t origin1, std::uint64_t context, std::uint64_t ticket) noexcept {
        if (origin0 == 0 && origin1 == 0 && context == 0 && ticket == 0) {
            return;
        }

        const abi::Token owner{{origin0, origin1}, context, ticket};
        (void)polyglue_provider_release(owner, nullptr);
    }

    // Releases a weak ticket the same way. Releasing it never affects the provider it names.
    static void forget(std::uint64_t origin0, std::uint64_t origin1, std::uint64_t context, std::uint64_t ticket) noexcept {
        if (origin0 == 0 && origin1 == 0 && context == 0 && ticket == 0) {
            return;
        }

        const abi::Token weak{{origin0, origin1}, context, ticket};
        (void)polyglue_weak_release(weak, nullptr);
    }
};

}  // namespace polyglue::detail

#endif
