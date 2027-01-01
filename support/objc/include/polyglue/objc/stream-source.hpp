#pragma once

#import <polyglue/objc/stream.h>

#include <polyglue/objc/stream-items.hpp>

// The native part of a stream.
@interface PolyGlueStream ()
- (instancetype)initWithSource:(polyglue::abi::Token)source items:(polyglue::objc::StreamItems)items;
- (polyglue::abi::Token)source;
@end
