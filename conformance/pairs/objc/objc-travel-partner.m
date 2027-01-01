#import "objc-travel-partner.h"

#import "host-distance.h"
#import "host-mark.h"
#import "objc-failure.h"
#import "pairs-journey.h"
#import "rails-gauge.h"
#import "rails-rail.h"
#import "roads-road.h"
#import "units-span.h"
#import "units-width.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcTravelPartner ()

@property(atomic, strong, nullable) HostMark *mark;

@end

@implementation ObjcTravelPartner

- (nullable HostMark *)nextMark:(HostMark *)mark error:(NSError *_Nullable *_Nullable)error {
    self.mark = [self follow:mark];
    return self.mark;
}

- (nullable HostMark *)keptMarkWithError:(NSError *_Nullable *_Nullable)error {
    HostMark *mark = self.mark;

    if (mark == nil) {
        [ObjcFailure fail:@"The Objective-C partner keeps no mark" error:error];
    }

    return mark;
}

- (void)laterMark:(HostMark *)mark completion:(void (^)(HostMark *_Nullable result, NSError *_Nullable error))completion {
    [self later:^{
      completion([self follow:mark], nil);
    }];
}

- (nullable HostMark *)wrongMarkWithError:(NSError *_Nullable *_Nullable)error {
    return [[HostMark alloc] initWithLabel:@"wrong" weight:-1];
}

- (nullable HostDistance *)twice:(HostDistance *)length error:(NSError *_Nullable *_Nullable)error {
    return [self doubled:length];
}

- (nullable NSArray<id> *)twiceAll:(NSArray<UnitsSpan *> *)spans extra:(nullable HostDistance *)extra error:(NSError *_Nullable *_Nullable)error {
    NSMutableArray<id> *lengths = [NSMutableArray array];

    for (UnitsSpan *span in spans) {
        [lengths addObject:[self doubled:span.length]];
    }

    [lengths addObject:extra == nil ? NSNull.null : [self doubled:extra]];
    return lengths;
}

- (nullable RoadsRoad *)widen:(RoadsRoad *)way error:(NSError *_Nullable *_Nullable)error {
    UnitsSpan *span = [[UnitsSpan alloc] initWithStart:way.span.start length:[self doubled:way.span.length]];
    return [[RoadsRoad alloc] initWithName:[way.name stringByAppendingString:@"+"] span:span];
}

- (void)wrongGauge:(RailsGauge *)gauge completion:(void (^)(RailsGauge *_Nullable result, NSError *_Nullable error))completion {
    [self later:^{
      UnitsWidth *width = [[UnitsWidth alloc] initWithLength:[[HostDistance alloc] initWithMeters:-1]];
      completion([[RailsGauge alloc] initWithWidth:width], nil);
    }];
}

- (nullable UnitsSpan *)combine:(RoadsRoad *)way rail:(RailsRail *)rail error:(NSError *_Nullable *_Nullable)error {
    HostDistance *length = [[HostDistance alloc] initWithMeters:way.span.length.meters + rail.span.length.meters];
    return [[UnitsSpan alloc] initWithStart:way.span.start length:length];
}

- (nullable PairsJourney *)plan:(RoadsRoad *)way rail:(RailsRail *)rail error:(NSError *_Nullable *_Nullable)error {
    const double meters = way.span.length.meters + rail.span.length.meters + rail.gauge.meters;
    return [[PairsJourney alloc] initWithWay:way rail:rail total:[[HostDistance alloc] initWithMeters:meters]];
}

- (HostMark *)follow:(HostMark *)mark {
    return [[HostMark alloc] initWithLabel:[mark.label stringByAppendingString:@"+"] weight:mark.weight * 2];
}

- (HostDistance *)doubled:(HostDistance *)length {
    return [[HostDistance alloc] initWithMeters:length.meters * 2];
}

- (void)later:(dispatch_block_t)work {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_MSEC), dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), work);
}

@end

NS_ASSUME_NONNULL_END
