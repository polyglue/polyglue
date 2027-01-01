#import "objc-greeting-listener.h"

#import "greetings-greeting.h"

@implementation ObjcGreetingListener {
    NSString *storedText;
}

- (NSString *)text {
    return storedText ?: @"";
}

- (BOOL)onGreeting:(GreetingsGreeting *)greeting error:(NSError **)error {
    (void)error;
    storedText = [greeting.text copy];
    return YES;
}

@end
