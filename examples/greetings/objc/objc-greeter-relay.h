#import "greetings-greeter-relay.h"

#pragma once

NS_ASSUME_NONNULL_BEGIN

// The relay greets with the C++ greeter it receives and hands the same greeter back.
@interface ObjcGreeterRelay : NSObject <GreetingsGreeterRelay>
@end

NS_ASSUME_NONNULL_END
