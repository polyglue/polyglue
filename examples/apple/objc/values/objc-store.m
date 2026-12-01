#import "objc-store.h"

@implementation ObjcStore
- (PolyGlueMessagesPacket *)echo:(PolyGlueMessagesPacket *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (NSString *)text:(NSString *)input error:(NSError **)error {
    if ([input isEqualToString:@"provider error"]) {
        if (error != NULL) {
            *error = [NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusProviderFailed userInfo:nil];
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
