#import "greetings-greeting-listener.h"

#pragma once

NS_ASSUME_NONNULL_BEGIN

// The listener refuses every greeting, so its error crosses into C++ and back to the Objective-C caller.
@interface ObjcRefusingListener : NSObject <GreetingsGreetingListener>
@end

NS_ASSUME_NONNULL_END
