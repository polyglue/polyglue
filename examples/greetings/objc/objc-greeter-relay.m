#import "objc-greeter-relay.h"

@implementation ObjcGreeterRelay

- (nullable PolyGlueGreetingsGreeter *)forward:(PolyGlueGreetingsGreeter *)greeter name:(NSString *)name error:(NSError **)error {
    if ([greeter greet:name error:error] == nil) {
        return nil;
    }

    return greeter;
}

@end
