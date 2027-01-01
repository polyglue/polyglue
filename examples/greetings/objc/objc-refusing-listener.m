#import "objc-refusing-listener.h"

#import "greetings-greeting.h"

@implementation ObjcRefusingListener

- (BOOL)onGreeting:(GreetingsGreeting *)greeting error:(NSError **)error {
    (void)greeting;

    if (error != NULL) {
        *error = [NSError errorWithDomain:@"ObjcRefusingListener" code:1 userInfo:@{NSLocalizedDescriptionKey : @"The listener refused"}];
    }

    return NO;
}

@end
