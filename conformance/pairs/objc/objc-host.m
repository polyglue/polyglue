#import "objc-host.h"

#import <polyglue/objc/error.h>
#import <polyglue/objc/service-registry.h>
#import "objc-buffer-consumer.h"
#import "objc-buffer-partner.h"
#import "objc-clerk.h"
#import "objc-consumer.h"
#import "objc-flow-consumer.h"
#import "objc-flow-partner.h"
#import "objc-model-consumer.h"
#import "objc-model-partner.h"
#import "objc-object-consumer.h"
#import "objc-object-partner.h"
#import "objc-partner.h"
#import "objc-slot-consumer.h"
#import "objc-slot-partner.h"
#import "objc-stamp-consumer.h"
#import "objc-stamp-partner.h"
#import "objc-travel-consumer.h"
#import "objc-travel-partner.h"
#import "pairs-clerk.h"
#import "pairs-roster.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcHost

static id<PairsClerk> _Nullable metClerk = nil;

+ (BOOL)run:(NSString *)action other:(NSString *)other {
    if ([action isEqualToString:@"join"]) {
        return [self join:other];
    }

    if ([action isEqualToString:@"verify"]) {
        return [self verify:other];
    }

    if ([action isEqualToString:@"attach"]) {
        return [self attach:other];
    }

    if ([action isEqualToString:@"detach"]) {
        return [self detach];
    }

    if ([action isEqualToString:@"meet"]) {
        return [self meet:other];
    }

    if ([action isEqualToString:@"miss"]) {
        return [self miss:other];
    }

    [NSException raise:NSInvalidArgumentException format:@"Objective-C has no action %@", action];
    return NO;
}

+ (BOOL)join:(NSString *)host {
    NSError *error = nil;
    const BOOL first = [PairsRoster join:host partner:[[ObjcPartner alloc] init] error:&error] && [PairsRoster joinStamps:host partner:[[ObjcStampPartner alloc] init] error:&error] && [PairsRoster joinModels:host partner:[[ObjcModelPartner alloc] init] error:&error] && [PairsRoster joinObjects:host partner:[[ObjcObjectPartner alloc] init] error:&error];
    const BOOL joined = first && [PairsRoster joinFlows:host partner:[[ObjcFlowPartner alloc] init] error:&error] && [PairsRoster joinBuffers:host partner:[[ObjcBufferPartner alloc] init] error:&error] && [PairsRoster joinSlots:host partner:[[ObjcSlotPartner alloc] init] error:&error] && [PairsRoster joinTravels:host partner:[[ObjcTravelPartner alloc] init] error:&error];
    return [self require:joined ? @YES : nil error:error] != nil;
}

+ (BOOL)verify:(NSString *)provider {
    NSError *error = nil;
    ObjcRecorder *recorder = [[ObjcRecorder alloc] initWithProvider:provider];
    [[[ObjcConsumer alloc] initWithPartner:[ObjcHost require:[PairsRoster find:provider error:&error] error:error] recorder:recorder] verify];
    [[[ObjcStampConsumer alloc] initWithPartner:[ObjcHost require:[PairsRoster findStamps:provider error:&error] error:error] recorder:recorder] verify];
    [[[ObjcModelConsumer alloc] initWithPartner:[ObjcHost require:[PairsRoster findModels:provider error:&error] error:error] recorder:recorder] verify];
    [[[ObjcObjectConsumer alloc] initWithPartner:[ObjcHost require:[PairsRoster findObjects:provider error:&error] error:error] recorder:recorder] verify];
    [[[ObjcSlotConsumer alloc] initWithPartner:[ObjcHost require:[PairsRoster findSlots:provider error:&error] error:error] recorder:recorder] verify];
    [[[ObjcFlowConsumer alloc] initWithPartner:[ObjcHost require:[PairsRoster findFlows:provider error:&error] error:error] recorder:recorder] verify];
    [[[ObjcBufferConsumer alloc] initWithPartner:[ObjcHost require:[PairsRoster findBuffers:provider error:&error] error:error] recorder:recorder] verify];
    [[[ObjcTravelConsumer alloc] initWithPartner:[ObjcHost require:[PairsRoster findTravels:provider error:&error] error:error] recorder:recorder] verify];
    return YES;
}

+ (BOOL)attach:(NSString *)host {
    NSError *error = nil;
    const BOOL set = [PolyGlueServiceRegistry set:@protocol(PairsClerk) object:[[ObjcClerk alloc] initWithNumber:9] error:&error];
    [self require:set ? @YES : nil error:error];
    return [[[PolyGlueServiceRegistry get:@protocol(PairsClerk) error:NULL] nameWithError:NULL] isEqualToString:[host stringByAppendingString:@":9"]];
}

// Reports whether Objective-C left the process runtime. Another host can still hold an object of Objective-C for a moment.
+ (BOOL)detach {
    NSError *error = nil;
    const BOOL closed = [PolyGlueServiceRegistry closeWithTimeoutMilliseconds:100 error:&error];
    [self require:closed || error.code == PolyGlueStatusDrainPending ? @YES : nil error:error];
    return closed;
}

// Calls the clerk of a host before it detaches, and miss finds the slot empty after that.
+ (BOOL)meet:(NSString *)provider {
    NSError *error = nil;
    metClerk = [self require:[PolyGlueServiceRegistry get:@protocol(PairsClerk) error:&error] error:error];
    return [[metClerk nameWithError:NULL] isEqualToString:[provider stringByAppendingString:@":9"]];
}

+ (BOOL)miss:(NSString *)provider {
    id<PairsClerk> clerk = metClerk;
    metClerk = nil;
    [[[ObjcRecorder alloc] initWithProvider:provider] require:[ObjcSlotConsumer isEmpty:clerk] id:@"services.slot.host-detach" usage:@"input-output"];
    return YES;
}

+ (id)require:(nullable id)value error:(nullable NSError *)error {
    if (value == nil) {
        [NSException raise:NSInternalInconsistencyException format:@"%@", error];
    }

    return (id _Nonnull)value;
}

@end

int32_t objc_host_run(const char *action, const char *other) {
    @autoreleasepool {
        @try {
            return [ObjcHost run:@(action) other:@(other)] ? 1 : 0;
        } @catch (NSException *failure) {
            fprintf(stderr, "%s\n", failure.reason.UTF8String);
            return -1;
        }
    }
}

NS_ASSUME_NONNULL_END
