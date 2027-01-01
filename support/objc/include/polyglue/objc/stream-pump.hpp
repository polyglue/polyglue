#pragma once

#import <polyglue/objc/stream.h>

#include <polyglue/objc/stream-items.hpp>

// Moves the items of a stream of Objective-C into a native one, one at a time and only when its reader asks.
@interface PolyGlueStreamPump : NSObject
+ (polyglue::abi::Token)pump:(PolyGlueStream*)stream items:(polyglue::objc::StreamItems)items;
@end
