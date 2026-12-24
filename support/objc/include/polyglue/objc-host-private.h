#pragma once

#import <Foundation/Foundation.h>

#include <polyglue/host-attachment.hpp>

NS_ASSUME_NONNULL_BEGIN

namespace polyglue {

// The one attachment of Objective-C in the process runtime. Objects, blocks and observations are bound in it.
class ObjcHost {
   public:
    static bool scope(abi::Token &output, NSError *_Nullable *_Nullable error);
    // Marks a ticket as held by Objective-C, so a call through it fails once Objective-C closes.
    static Status hold(abi::Token ticket) noexcept;
    static detail::HostAttachment &attachment() noexcept;

   private:
    static std::uint8_t POLYGLUE_CALL isCurrent(void *host) noexcept;
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
