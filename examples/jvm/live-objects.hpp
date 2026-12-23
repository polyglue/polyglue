#ifndef POLYGLUE_EXAMPLE_LIVE_OBJECTS_HPP
#define POLYGLUE_EXAMPLE_LIVE_OBJECTS_HPP

#include <polyglue/abi.h>
#include <polyglue/service.h>

#include <cstdint>
#include <map>
#include <polyglue/runtime-error.hpp>
#include <string>

namespace polyglue::example {

// Counts the native objects the app keeps alive, so the JVM checks can prove that a failed call leaves none behind.
class LiveObjects {
   public:
    static std::map<std::string, std::int64_t> count() {
        abi::Token context{};
        require(polyglue_runtime_context(&context, nullptr));
        abi::ContextCounts counts{};
        counts.header = {abi::abiVersion, sizeof(abi::ContextCounts)};
        require(polyglue_context_counts_read(context, &counts, nullptr));
        return {{"cancellations", word(counts.cancellations)}, {"operations", word(counts.operations)}, {"providers", word(counts.providers)}, {"references", word(counts.references)}, {"streams", word(counts.streams)}};
    }

   private:
    static std::int64_t word(std::uint64_t value) noexcept {
        return static_cast<std::int64_t>(value);
    }

    static void require(abi::Status status) {
        if (status != Status::Ok) {
            throw RuntimeError(static_cast<Status>(status));
        }
    }
};

}  // namespace polyglue::example

#endif
