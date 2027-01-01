#import "objc-greeter-relay.h"

#import "greetings-greeter.h"

@implementation ObjcGreeterRelay

- (nullable GreetingsGreeter *)forward:(GreetingsGreeter *)greeter name:(NSString *)name error:(NSError **)error {
    if ([greeter greet:name error:error] == nil) {
        return nil;
    }

    return greeter;
}

@end
