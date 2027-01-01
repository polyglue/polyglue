#import "objc-store.h"

#import <polyglue/objc/error.h>
#import "messages-letter.h"

@implementation ObjcStore
- (MessagesLetter *)echo:(MessagesLetter *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (NSString *)text:(NSString *)input error:(NSError **)error {
    if ([input isEqualToString:@"provider error"]) {
        if (error != NULL) {
            *error = [NSError errorWithDomain:PolyGlueErrorDomain code:PolyGlueStatusProviderFailed userInfo:nil];
        }

        return nil;
    }

    if ([input isEqualToString:@"invalid Objective-C result"]) {
        const unichar surrogate = 0xd800;
        return [NSString stringWithCharacters:&surrogate length:1];
    }

    return input;
}

- (NSData *)binary:(NSData *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (BOOL)length:(NSString *)input result:(uint64_t *)result error:(NSError **)error {
    (void)error;
    *result = [input lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
    return YES;
}
@end
