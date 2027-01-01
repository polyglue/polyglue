#import "objc-travel-consumer.h"

#import <polyglue/objc/error.h>
#import "host-distance.h"
#import "host-mark.h"
#import "objc-answer.h"
#import "pairs-journey.h"
#import "rails-gauge.h"
#import "rails-rail.h"
#import "roads-road.h"
#import "units-span.h"
#import "units-width.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcTravelConsumer ()

@property(nonatomic, readonly) id<PairsTravelPartner> partner;
@property(nonatomic, readonly) ObjcRecorder *recorder;

@end

@implementation ObjcTravelConsumer

- (instancetype)initWithPartner:(id<PairsTravelPartner>)partner recorder:(ObjcRecorder *)recorder {
    self = [super init];

    if (self != nil) {
        _partner = partner;
        _recorder = recorder;
    }

    return self;
}

- (void)verify {
    [self verifyTypes];
    [self verifyModules];
}

- (void)verifyTypes {
    [self requireType:[[self.partner nextMark:[self mark:@"pin" weight:1.5] error:NULL] isEqual:[self mark:@"pin+" weight:3]] id:@"descriptor-resolution"];
    NSArray<UnitsSpan *> *spans = @[ [self span:@"a" meters:1], [self span:@"b" meters:2.5] ];
    NSArray<id> *all = [self.partner twiceAll:spans extra:[self distance:4] error:NULL];
    NSArray<id> *some = [self.partner twiceAll:spans extra:nil error:NULL];
    NSArray<id> *known = @[ [self distance:2], [self distance:5] ];
    [self requireType:[all isEqualToArray:[known arrayByAddingObject:[self distance:8]]] && [some isEqualToArray:[known arrayByAddingObject:NSNull.null]] id:@"both-conversions"];
    const NSInteger sent = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner nextMark:[self mark:@"pin" weight:-1] error:error] != nil;
    }];
    const NSInteger received = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner wrongMarkWithError:error] != nil;
    }];
    [self requireType:[self rejectsRecords] && sent == PolyGlueStatusConversionFailed && received == PolyGlueStatusConversionFailed id:@"invalid-input"];
    ObjcAnswer *later = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner laterMark:[self mark:@"late" weight:2] completion:done];
    }];
    const BOOL kept = [[self.partner keptMarkWithError:NULL] isEqual:[self mark:@"pin+" weight:3]];
    [self requireType:kept && [later.value isEqual:[self mark:@"late+" weight:4]] id:@"lifetime"];
    [self requireType:[[self.partner twice:[self distance:21.5] error:NULL] isEqual:[self distance:43]] id:@"separate-module-import"];
}

// Records of other modules hold a distance that its adapter rejects, in a call and in an async argument and result.
- (BOOL)rejectsRecords {
    RoadsRoad *wrong = [[RoadsRoad alloc] initWithName:@"A1" span:[self span:@"north" meters:-1]];
    const NSInteger sent = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner widen:wrong error:error] != nil;
    }];
    return sent == PolyGlueStatusConversionFailed && [self gaugeStatus:-1] == PolyGlueStatusConversionFailed && [self gaugeStatus:1] == PolyGlueStatusConversionFailed;
}

- (NSInteger)gaugeStatus:(double)meters {
    ObjcAnswer *answer = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      UnitsWidth *width = [[UnitsWidth alloc] initWithLength:[self distance:meters]];
      [self.partner wrongGauge:[[RailsGauge alloc] initWithWidth:width] completion:done];
    }];
    return answer.error.code;
}

- (void)verifyModules {
    RoadsRoad *way = [[RoadsRoad alloc] initWithName:@"A1" span:[self span:@"north" meters:10]];
    RailsRail *rail = [[RailsRail alloc] initWithGauge:[self distance:1.5] span:[self span:@"south" meters:3]];
    NSArray<id> *lengths = [self.partner twiceAll:@[ way.span, rail.span ] extra:nil error:NULL];
    [self requireModule:[lengths isEqualToArray:@[ [self distance:20], [self distance:6], NSNull.null ]] id:@"imports"];
    RoadsRoad *wide = [[RoadsRoad alloc] initWithName:@"A1+" span:[self span:@"north" meters:20]];
    [self requireModule:[[self.partner widen:way error:NULL] isEqual:wide] id:@"aliases"];
    [self requireModule:[[self.partner combine:way rail:rail error:NULL] isEqual:[self span:@"north" meters:13]] id:@"independent-paths"];
    PairsJourney *journey = [[PairsJourney alloc] initWithWay:way rail:rail total:[self distance:14.5]];
    [self requireModule:[[self.partner plan:way rail:rail error:NULL] isEqual:journey] id:@"dependency-graph"];
}

- (HostMark *)mark:(NSString *)label weight:(double)weight {
    return [[HostMark alloc] initWithLabel:label weight:weight];
}

- (HostDistance *)distance:(double)meters {
    return [[HostDistance alloc] initWithMeters:meters];
}

- (UnitsSpan *)span:(NSString *)start meters:(double)meters {
    return [[UnitsSpan alloc] initWithStart:start length:[self distance:meters]];
}

- (void)requireType:(BOOL)condition id:(NSString *)name {
    [self.recorder require:condition id:[@"external-types.external." stringByAppendingString:name] usage:@"custom-type"];
}

- (void)requireModule:(BOOL)condition id:(NSString *)name {
    [self.recorder require:condition id:[@"modules.module." stringByAppendingString:name] usage:@"input-output"];
}

@end

NS_ASSUME_NONNULL_END
