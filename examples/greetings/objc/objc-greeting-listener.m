#import "objc-greeting-listener.h"

@implementation ObjcGreetingListener {
    NSString *storedText;
}

- (NSString *)text {
    return storedText ?: @"";
}

- (BOOL)onGreeting:(PolyGlueGreetingsGreeting *)greeting error:(NSError **)error {
    (void)error;
    storedText = [greeting.text copy];
    return YES;
}

@end
