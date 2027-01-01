#import "greetings-greeting-listener.h"

#pragma once

NS_ASSUME_NONNULL_BEGIN

// The listener keeps the text of the last greeting C++ announced to it.
@interface ObjcGreetingListener : NSObject <GreetingsGreetingListener>
@property(nonatomic, readonly, copy) NSString *text;
@end

NS_ASSUME_NONNULL_END
