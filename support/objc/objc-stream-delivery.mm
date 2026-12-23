#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-status.h>
#import <polyglue/objc-stream-delivery-private.h>

#include <atomic>

@implementation PolyGlueObjcStreamDelivery {
    void (^storedReceiver)(id _Nullable, NSError *_Nullable);
    std::atomic<bool> storedDelivered;
}

- (instancetype)initWithReceiver:(void (^)(id _Nullable, NSError *_Nullable))receiver {
    self = [super init];

    if (self != nil) {
        storedReceiver = [receiver copy];
        storedDelivered = false;
    }

    return self;
}

- (void)deliver:(id _Nullable)item error:(NSError *_Nullable)error {
    if (!storedDelivered.exchange(true)) {
        storedReceiver(item, error);
    }
}

- (void)dealloc {
    if (!storedDelivered.exchange(true)) {
        NSDictionary *info = @{NSLocalizedDescriptionKey : @"The stream producer released its deliver block without calling it"};
        storedReceiver(nil, [NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusProviderFailed userInfo:info]);
    }
}
@end
