#ifndef POLYGLUE_WORD_REFERENCES_HPP
#define POLYGLUE_WORD_REFERENCES_HPP

#include <polyglue/abi.h>

#include <cstdint>

namespace polyglue::detail {

// Releases an owner token that crossed the boundary as four words. An empty token was never written, so it holds nothing to release.
class WordReferences {
   public:
    static void release(std::uint64_t origin0, std::uint64_t origin1, std::uint64_t context, std::uint64_t ticket) noexcept {
        if (origin0 == 0 && origin1 == 0 && context == 0 && ticket == 0) {
            return;
        }

        const polyglue_token owner{{origin0, origin1}, context, ticket};
        (void)polyglue_provider_release(owner);
    }
};

}  // namespace polyglue::detail

#endif
