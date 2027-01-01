#pragma once

#import <polyglue/objc/data.h>

#include <polyglue/data-ref-abi.hpp>

// The native part of a shared buffer.
@interface PolyGlueData ()
- (instancetype)initWithOwner:(polyglue::detail::DataOwner&&)owner;
- (polyglue::abi::Token)token;
@end
