#ifndef JOURNAL_CPP_ARCHIVE_HPP
#define JOURNAL_CPP_ARCHIVE_HPP

#include <atomic>
#include <cstdint>
#include <journal.hpp>

namespace app::journal {

// The archive completes with a count above 2^63, so the caller proves the unsigned 64-bit value stays exact.
class CppArchive final : public Archive::Provider {
   public:
    CppArchive() noexcept {
        ++storedOpened;
    }

    // The archives C++ has opened, so a check can prove that shared() opens one archive and create() opens a new one each time.
    static int32_t opened() noexcept {
        return storedOpened.load();
    }

    void total(polyglue::Completion<uint64_t> completion) override {
        (void)completion.complete(UINT64_C(18446744073709551557));
    }

   private:
    static inline std::atomic<int32_t> storedOpened{0};
};

}  // namespace app::journal

#endif
