#ifndef POLYGLUE_CONTEXT_HPP
#define POLYGLUE_CONTEXT_HPP

#include <atomic>
#include <cstdint>

namespace polyglue {

struct Context {
    std::atomic<std::uint64_t> live_providers{0};
    bool closing = false;
};

}  // namespace polyglue

#endif
