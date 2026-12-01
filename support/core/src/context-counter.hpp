#ifndef POLYGLUE_CONTEXT_COUNTER_HPP
#define POLYGLUE_CONTEXT_COUNTER_HPP

#include <cstddef>

namespace polyglue {

// Each counter names one kind of live object a context can limit, in the order of polyglue_context_options.
enum class ContextCounter : std::size_t {
    providers,
    operations,
    cancellations,
    values,
    references,
    attachments,
    streams,
    data,
};

}  // namespace polyglue

#endif
