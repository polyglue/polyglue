#import "objc-buffer-partner.h"

#import <polyglue/objc/data.h>
#import "objc-bytes.h"
#import "objc-failure.h"
#import "objc-gate.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcBufferPartner ()

@property(atomic, strong, nullable) PolyGlueData *data;

@end

@implementation ObjcBufferPartner {
    ObjcGate *storedGate;
}

- (instancetype)init {
    self = [super init];

    if (self != nil) {
        storedGate = [[ObjcGate alloc] init];
    }

    return self;
}

- (BOOL)checksum:(NSData *)data result:(uint32_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = [ObjcBytes sum:data];
    return YES;
}

// A view arrives as NSData of its own, so nothing that Objective-C keeps reads the memory of the caller.
- (BOOL)readsOldViewWithResult:(BOOL *)result error:(NSError *_Nullable *_Nullable)error {
    *result = NO;
    return YES;
}

- (BOOL)advance:(NSMutableData *)data error:(NSError *_Nullable *_Nullable)error {
    uint8_t *items = data.mutableBytes;

    for (NSUInteger index = 0; index < data.length; ++index) {
        ++items[index];
    }

    return YES;
}

- (BOOL)keep:(PolyGlueData *)data error:(NSError *_Nullable *_Nullable)error {
    self.data = data;
    return YES;
}

- (BOOL)keepSlice:(PolyGlueData *)data offset:(int32_t)offset length:(int32_t)length error:(NSError *_Nullable *_Nullable)error {
    self.data = [data sliceWithOffset:(NSUInteger)offset length:(NSUInteger)length error:error];
    return self.data != nil;
}

- (nullable PolyGlueData *)keptWithError:(NSError *_Nullable *_Nullable)error {
    PolyGlueData *data = self.data;

    if (data == nil) {
        [ObjcFailure fail:@"The Objective-C partner keeps no bytes" error:error];
    }

    return data;
}

- (BOOL)dropWithError:(NSError *_Nullable *_Nullable)error {
    self.data = nil;
    return YES;
}

- (nullable PolyGlueData *)create:(int32_t)first size:(int32_t)size error:(NSError *_Nullable *_Nullable)error {
    self.data = [ObjcBytes create:first size:size error:error];
    return self.data;
}

- (void)sumWhenOpen:(PolyGlueData *)data completion:(void (^)(uint32_t result, NSError *_Nullable error))completion {
    [storedGate wait:^{
      NSError *error = nil;
      NSData *bytes = [data bytesWithError:&error];
      completion(bytes == nil ? 0 : [ObjcBytes sum:bytes], error);
    }];
}

- (BOOL)openWithError:(NSError *_Nullable *_Nullable)error {
    [storedGate open];
    return YES;
}

@end

NS_ASSUME_NONNULL_END
