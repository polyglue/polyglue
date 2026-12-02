#pragma once

#import "greetings-objc.h"

NS_ASSUME_NONNULL_BEGIN

// The listener refuses every greeting, so its error crosses into C++ and back to the Objective-C caller.
@interface ObjcRefusingListener : NSObject <GreetingsGreetingListener>
@end

NS_ASSUME_NONNULL_END
