#import <polyglue/objc/error.h>

#include <atomic>
#include <polyglue/objc/stream-delivery.hpp>

@implementation PolyGlueStreamDelivery {
    void (^storedReceiver)(id, NSError *);
    std::atomic<bool> storedDelivered;
}

- (instancetype)initWithReceiver:(void (^)(id, NSError *))receiver {
    self = [super init];

    if (self != nil) {
        storedReceiver = [receiver copy];
    }

    return self;
}

- (void)deliver:(id)item error:(NSError *)error {
    if (!storedDelivered.exchange(true)) {
        storedReceiver(item, error);
    }
}

- (void)dealloc {
    [self deliver:nil error:[NSError errorWithDomain:PolyGlueErrorDomain code:PolyGlueStatusProviderFailed userInfo:@{NSLocalizedDescriptionKey : @"The producer released its deliver block without calling it"}]];
}

@end
