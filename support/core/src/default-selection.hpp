#ifndef POLYGLUE_DEFAULT_SELECTION_HPP
#define POLYGLUE_DEFAULT_SELECTION_HPP

#include <cstdint>
#include <memory>

#include "attachment.hpp"

namespace polyglue {

// The default selection names the context, and optionally the attachment, that the global registry belongs to.
struct DefaultSelection {
    std::uint64_t ticket = 0;
    std::uint64_t context = 0;
    std::shared_ptr<Attachment> owner;
};

}  // namespace polyglue

#endif
