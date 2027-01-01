#import "objc-slot-consumer.h"

#import <polyglue/objc/error.h>
#import <polyglue/objc/service-registry.h>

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
    return clerk != nil && ![PolyGlueServiceRegistry contains:@protocol(PairsClerk) error:NULL] && status == PolyGlueStatusMissingService;
}

- (void)verify {
    const BOOL cleared = [PolyGlueServiceRegistry clear:@protocol(PairsClerk) error:NULL];
    id<PairsClerk> clerk = [PolyGlueServiceRegistry get:@protocol(PairsClerk) error:NULL];
    [self require:cleared && [ObjcSlotConsumer isEmpty:clerk] id:@"missing-service"];
    const BOOL set = [self.partner setClerk:1 error:NULL];
    [self require:set && [self is:clerk number:1] id:@"set"];
    const BOOL replaced = [self.partner setClerk:2 error:NULL];
    [self require:replaced && [self is:clerk number:2] id:@"replace"];
    const BOOL emptied = [self.partner clearClerkWithError:NULL];
    [self require:emptied && [ObjcSlotConsumer isEmpty:clerk] id:@"clear"];
}

- (BOOL)is:(nullable id<PairsClerk>)clerk number:(int32_t)number {
    NSString *expected = [NSString stringWithFormat:@"%@:%d", self.recorder.provider, number];
    return [PolyGlueServiceRegistry contains:@protocol(PairsClerk) error:NULL] && [[clerk nameWithError:NULL] isEqualToString:expected];
}

- (void)require:(BOOL)condition id:(NSString *)name {
    [self.recorder require:condition id:[@"services.slot." stringByAppendingString:name] usage:@"input-output"];
}

@end

NS_ASSUME_NONNULL_END
