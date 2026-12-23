#import "objc-slot-consumer.h"

#import <polyglue/objc-service-observation.h>
#import <polyglue/objc-status.h>
#import "objc-counter.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcSlotConsumer ()

@property(nonatomic, readonly) id<PairsSlotPartner> partner;
@property(nonatomic, readonly) ObjcRecorder *recorder;

@end

@implementation ObjcSlotConsumer

- (instancetype)initWithPartner:(id<PairsSlotPartner>)partner recorder:(ObjcRecorder *)recorder {
    self = [super init];

    if (self != nil) {
        _partner = partner;
        _recorder = recorder;
    }

    return self;
}

+ (BOOL)isEmpty:(nullable id<PairsClerk>)clerk {
    const NSInteger status = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [clerk nameWithError:error] != nil;
    }];
    return clerk != nil && ![PairsClerkService containsWithError:NULL] && status == PolyGlueStatusMissingService;
}

- (void)verify {
    const BOOL cleared = [PairsClerkService clearWithError:NULL];
    id<PairsClerk> clerk = [PairsClerkService getWithError:NULL];
    [self require:cleared && [ObjcSlotConsumer isEmpty:clerk] id:@"missing-service"];
    ObjcCounter *signals = [[ObjcCounter alloc] initWithLabel:@"signals" start:0];
    dispatch_queue_t queue = dispatch_queue_create("conformance.pairs.signals", DISPATCH_QUEUE_SERIAL);
    PolyGlueObjcServiceObservation *observation = [PairsClerkService
        observeOnQueue:queue
               handler:^{
                 int32_t total = 0;
                 [signals add:1 result:&total error:NULL];
               }
                 error:NULL];
    const BOOL set = [self.partner setClerk:1 error:NULL] && [self waitFor:signals above:0];
    [self require:[self is:clerk number:1] id:@"set"];
    const BOOL notified = [self.partner notifyClerkWithError:NULL] && [self waitFor:signals above:1];
    const BOOL replaced = [self.partner setClerk:2 error:NULL];
    [self require:replaced && [self is:clerk number:2] id:@"replace"];
    [observation close];
    // A handler that is already in the queue may still run, and it runs before this block.
    dispatch_sync(queue, ^{
                  });
    const int32_t count = signals.total;
    const BOOL emptied = [self.partner clearClerkWithError:NULL];
    [self require:observation != nil && set && notified && signals.total == count id:@"observe"];
    [self require:emptied && [ObjcSlotConsumer isEmpty:clerk] id:@"clear"];
}

- (BOOL)waitFor:(ObjcCounter *)signals above:(int32_t)count {
    return [ObjcRecorder becomes:^BOOL {
      return signals.total > count;
    }];
}

- (BOOL)is:(nullable id<PairsClerk>)clerk number:(int32_t)number {
    NSString *expected = [NSString stringWithFormat:@"%@:%d", self.recorder.provider, number];
    return [PairsClerkService containsWithError:NULL] && [[clerk nameWithError:NULL] isEqualToString:expected];
}

- (void)require:(BOOL)condition id:(NSString *)name {
    [self.recorder require:condition id:[@"services.slot." stringByAppendingString:name] usage:@"input-output"];
}

@end

NS_ASSUME_NONNULL_END
