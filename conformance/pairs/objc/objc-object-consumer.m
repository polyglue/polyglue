#import "objc-object-consumer.h"

#import "objc-counter.h"
#import "objc-named-counter.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcObjectConsumer ()

@property(nonatomic, readonly) id<PairsObjectPartner> partner;
@property(nonatomic, readonly) ObjcRecorder *recorder;

@end

@implementation ObjcObjectConsumer

- (instancetype)initWithPartner:(id<PairsObjectPartner>)partner recorder:(ObjcRecorder *)recorder {
    self = [super init];

    if (self != nil) {
        _partner = partner;
        _recorder = recorder;
    }

    return self;
}

- (void)verify {
    [self verifyOwnObjects];
    [self verifyCreatedObjects];
    [self verifyInheritance];
    [self verifyCallbacks];
}

// The caller implements these counters and the partner uses them.
- (void)verifyOwnObjects {
    ObjcCounter *own = [[ObjcCounter alloc] initWithLabel:@"till" start:5];
    ObjcCounter *other = [[ObjcCounter alloc] initWithLabel:@"door" start:50];
    [self requireInput:[[self.partner useCounter:own amount:2 error:NULL] isEqualToString:@"till:7"] id:@"both-directions"];
    [self requireInput:own.total == 7 && other.total == 50 id:@"identity"];
    id<PairsCounter> echoed = [self.partner echoCounter:own error:NULL];
    [self requireRoundTrip:[self add:3 to:echoed] == 10 && own.total == 10 && other.total == 50 id:@"identity"];
}

// The partner implements these counters and the caller uses them.
- (void)verifyCreatedObjects {
    id<PairsCounter> first = [self.partner createCounter:@"one" start:1 error:NULL];
    id<PairsCounter> second = [self.partner createCounter:@"two" start:100 error:NULL];
    [self requireInput:[[first labelWithError:NULL] isEqualToString:@"one"] && [[second labelWithError:NULL] isEqualToString:@"two"] id:@"factory"];
    [self requireInput:[self add:1 to:first] == 2 && [self add:1 to:second] == 101 && [self add:1 to:first] == 3 id:@"multiple-objects"];
    [self requireRoundTrip:[self add:1 to:[self.partner echoCounter:first error:NULL]] == 4 && [self add:1 to:first] == 5 id:@"factory"];
    [self requireRoundTrip:[self add:1 to:[self.partner echoCounter:second error:NULL]] == 102 && [self add:1 to:first] == 6 id:@"multiple-objects"];
    [self requireRoundTrip:[[self.partner useCounter:first amount:4 error:NULL] isEqualToString:@"one:10"] && [self add:1 to:first] == 11 id:@"both-directions"];
}

// A derived counter returns as its base, and a cast finds the derived interface again.
- (void)verifyInheritance {
    ObjcNamedCounter *own = [[ObjcNamedCounter alloc] initWithLabel:@"desk" owner:@"Ana"];
    [self requireInput:[[self.partner useNamed:own amount:4 error:NULL] isEqualToString:@"desk:Ana:4"] && [self add:1 to:own] == 5 id:@"inheritance"];
    id<PairsNamedCounter> created = [self.partner createNamed:@"safe" owner:@"Bia" error:NULL];
    id<PairsCounter> echoed = [self.partner echoNamed:created error:NULL];
    const BOOL shared = [self add:6 to:echoed] == 6 && [self add:1 to:created] == 7;
    NSError *missing = nil;
    id<PairsNamedCounter> derived = [PairsNamedCounterService cast:echoed error:NULL];
    id<PairsNamedCounter> plain = [PairsNamedCounterService cast:[self.partner createCounter:@"one" start:1 error:NULL] error:&missing];
    [self requireRoundTrip:shared && [[derived ownerWithError:NULL] isEqualToString:@"Bia"] && plain == nil && missing == nil id:@"inheritance"];
}

- (void)verifyCallbacks {
    ObjcCounter *calls = [[ObjcCounter alloc] initWithLabel:@"calls" start:0];
    PairsStep step = ^BOOL(int32_t value, int32_t *result, NSError **error) {
      int32_t count = 0;
      *result = value + 10;
      return [calls add:1 result:&count error:error];
    };
    int32_t answer = 0;
    BOOL refused = NO;
    const BOOL scoped = [self.partner callScoped:step result:&answer error:NULL] && answer == 36 && calls.total == 3;
    [self requireCallback:scoped && [self.partner refusesLateStepWithResult:&refused error:NULL] && refused && calls.total == 3 id:@"scoped"];
    const BOOL kept = [self.partner keep:step error:NULL] && [self.partner callKept:7 result:&answer error:NULL] && answer == 17 && calls.total == 4;
    const BOOL forgotten = [self.partner forgetWithError:NULL] && ![self.partner callKept:7 result:&answer error:NULL];
    [self requireCallback:kept && forgotten && calls.total == 4 id:@"retained"];
    [self requireCallback:[self.partner callOnce:step value:1 result:&refused error:NULL] && refused && calls.total == 5 id:@"one-shot"];
    PairsStep created = [self.partner createStep:20 error:NULL];
    const BOOL called = created != nil && created(2, &answer, NULL) && answer == 22;
    [self requireCallback:called && [self.partner callScoped:created result:&answer error:NULL] && answer == 66 id:@"return-values"];
}

// Returns the new total, or the minimum after a failure, which no case expects.
- (int32_t)add:(int32_t)amount to:(nullable id<PairsCounter>)counter {
    int32_t total = INT32_MIN;
    return [counter add:amount result:&total error:NULL] ? total : INT32_MIN;
}

- (void)requireInput:(BOOL)condition id:(NSString *)name {
    [self.recorder require:condition id:[@"interfaces.interface." stringByAppendingString:name] usage:@"input-output"];
}

- (void)requireRoundTrip:(BOOL)condition id:(NSString *)name {
    [self.recorder require:condition id:[@"interfaces.interface." stringByAppendingString:name] usage:@"round-trip"];
}

- (void)requireCallback:(BOOL)condition id:(NSString *)name {
    [self.recorder require:condition id:[@"callbacks.callback." stringByAppendingString:name] usage:@"callback-and-stream"];
}

@end

NS_ASSUME_NONNULL_END
