#ifndef JOURNAL_CPP_ARCHIVE_HPP
#define JOURNAL_CPP_ARCHIVE_HPP

#include <cstdint>
#include <polyglue-native.hpp>

namespace app::journal {

// The archive completes with a count above 2^63, so the caller proves the unsigned 64-bit value stays exact.
class CppArchive final : public Archive::Provider {
   public:
    void total(polyglue::Completion<uint64_t> completion) override {
        (void)completion.complete(UINT64_C(18446744073709551557));
    }
};

}  // namespace app::journal

#endif
