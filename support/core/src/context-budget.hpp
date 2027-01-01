#ifndef POLYGLUE_CONTEXT_BUDGET_HPP
#define POLYGLUE_CONTEXT_BUDGET_HPP

#include <cstddef>

namespace polyglue {

// Each budget names one amount a context can limit, in the order of abi::ContextOptions. The first three bound the whole context, and the others bound each attachment or each stream.
enum class ContextBudget : std::size_t {
    ownedBytes,
    temporaryBytes,
    accessLeases,
    attachmentRoots,
    attachmentQueuedBytes,
    streamQueuedBytes,
};

}  // namespace polyglue

#endif
