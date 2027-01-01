#import "objc-timeline-retoucher.h"

#import <polyglue/objc/data.h>
#import <polyglue/objc/result.h>
#import <polyglue/objc/stream.h>
#import <polyglue/objc/weak-ref.h>
#import "timeline-crowd.h"
#import "timeline-host.h"
#import "timeline-proof.h"
#import "timeline-watch.h"

@implementation ObjcTimelineRetoucher {
    PolyGlueData *storedPinned;
}

@synthesize developed = storedDeveloped;
@synthesize framed = storedFramed;
@synthesize kept = storedKept;
@synthesize streamed = storedStreamed;

- (instancetype)init {
    self = [super init];

    if (self != nil) {
        storedKept = @[];
    }

    return self;
}

- (nullable PolyGlueData *)pinned {
    return storedPinned;
}

- (BOOL)measure:(NSData *)photo result:(uint32_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    const uint8_t *bytes = photo.bytes;
    uint32_t sum = 0;

    for (NSUInteger index = 0; index < photo.length; index++) {
        sum += bytes[index];
    }

    *result = sum;
    return YES;
}

- (BOOL)brighten:(NSMutableData *)photo error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    uint8_t *bytes = photo.mutableBytes;

    for (NSUInteger index = 0; index < photo.length; index++) {
        bytes[index] += 10;
    }

    return YES;
}

- (BOOL)pin:(PolyGlueData *)photo error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    storedPinned = photo;
    return YES;
}

- (nullable PolyGlueData *)print:(int32_t)size error:(NSError *_Nullable *_Nullable)error {
    NSMutableData *bytes = [NSMutableData dataWithLength:(NSUInteger)size];
    uint8_t *printed = bytes.mutableBytes;

    for (int32_t index = 0; index < size; index++) {
        printed[index] = (uint8_t)(7 + index);
    }

    return [PolyGlueData dataWithBytesOfData:bytes error:error];
}

// Keeps the shared photo of the proof C++ passed and answers with a new proof one brighter.
- (nullable TimelineProof *)frame:(TimelineProof *)proof error:(NSError *_Nullable *_Nullable)error {
    storedFramed = proof.photo;
    NSMutableData *bytes = [[proof.photo bytesWithError:error] mutableCopy];

    if (bytes == nil) {
        return nil;
    }

    uint8_t *framed = bytes.mutableBytes;

    for (NSUInteger index = 0; index < bytes.length; index++) {
        framed[index] += 1;
    }

    PolyGlueData *photo = [PolyGlueData dataWithBytesOfData:bytes error:error];
    return photo == nil ? nil : [[TimelineProof alloc] initWithPhoto:photo caption:[proof.caption stringByAppendingString:@" framed"]];
}

// Keeps the shared photos C++ passed and answers with the extra photo first and the others reversed.
- (nullable NSArray<PolyGlueData *> *)gather:(NSArray<PolyGlueData *> *)photos extra:(PolyGlueData *_Nullable)extra error:(NSError *_Nullable *_Nullable)error {
    storedKept = [storedKept arrayByAddingObjectsFromArray:photos];
    NSMutableArray<PolyGlueData *> *gathered = [NSMutableArray array];

    if (extra != nil) {
        [gathered addObject:extra];
    }

    [gathered addObjectsFromArray:photos.reverseObjectEnumerator.allObjects];
    return gathered;
}

// Keeps the dusk photo C++ passed and answers with the dawn photo and a new noon photo.
- (nullable NSDictionary<NSString *, PolyGlueData *> *)shelve:(NSDictionary<NSString *, PolyGlueData *> *)album error:(NSError *_Nullable *_Nullable)error {
    if (album[@"dusk"] != nil) {
        storedKept = [storedKept arrayByAddingObject:album[@"dusk"]];
    }

    const uint8_t noon[] = {7};
    PolyGlueData *noonPhoto = [PolyGlueData dataWithBytesOfData:[NSData dataWithBytes:noon length:sizeof(noon)] error:error];

    if (noonPhoto == nil) {
        return nil;
    }

    NSMutableDictionary<NSString *, PolyGlueData *> *shelved = [NSMutableDictionary dictionaryWithObject:noonPhoto forKey:@"noon"];
    shelved[@"dawn"] = album[@"dawn"];
    return shelved;
}

// Keeps the shared photo C++ passed and answers with a new photo twice as bright.
- (nullable PolyGlueResult *)choose:(PolyGlueData *)photo error:(NSError *_Nullable *_Nullable)error {
    storedKept = [storedKept arrayByAddingObject:photo];
    NSMutableData *bytes = [[photo bytesWithError:error] mutableCopy];

    if (bytes == nil) {
        return nil;
    }

    uint8_t *doubled = bytes.mutableBytes;

    for (NSUInteger index = 0; index < bytes.length; index++) {
        doubled[index] *= 2;
    }

    PolyGlueData *chosen = [PolyGlueData dataWithBytesOfData:bytes error:error];
    return chosen == nil ? nil : [PolyGlueResult success:chosen];
}

- (nullable PolyGlueStream<PolyGlueWeakRef<TimelineHost *> *> *)members:(TimelineCrowd *)crowd error:(NSError *_Nullable *_Nullable)error {
    __block NSUInteger index = 0;

    return [PolyGlueStream streamWithProducer:^(void (^deliver)(PolyGlueWeakRef<TimelineHost *> *_Nullable, NSError *_Nullable)) {
      deliver(index < crowd.members.count ? crowd.members[index++] : nil, nil);
    }];
}

- (nullable PolyGlueStream<TimelineCrowd *> *)crowds:(TimelineCrowd *)crowd error:(NSError *_Nullable *_Nullable)error {
    __block BOOL sent = NO;
    TimelineCrowd *reversed = [[TimelineCrowd alloc] initWithMembers:crowd.members.reverseObjectEnumerator.allObjects rooms:crowd.rooms lead:crowd.lead];

    return [PolyGlueStream streamWithProducer:^(void (^deliver)(TimelineCrowd *_Nullable, NSError *_Nullable)) {
      deliver(sent ? nil : reversed, nil);
      sent = YES;
    }];
}

- (void)regroupLater:(PolyGlueWeakRef<TimelineHost *> *)lead crowd:(TimelineCrowd *)crowd completion:(void (^)(TimelineCrowd *_Nullable result, NSError *_Nullable error))completion {
    // clang-format off
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion([[TimelineCrowd alloc] initWithMembers:crowd.members.reverseObjectEnumerator.allObjects rooms:crowd.rooms lead:[PolyGlueResult success:lead]], nil);
    });
    // clang-format on
}

// Answers on a global queue with the last host C++ passed.
- (void)greet:(NSArray<TimelineHost *> *)hosts completion:(void (^)(TimelineHost *_Nullable result, NSError *_Nullable error))completion {
    // clang-format off
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion(hosts.lastObject, nil);
    });
    // clang-format on
}

// Keeps the shared photo C++ passed and answers on a global queue with a new photo one brighter.
- (void)develop:(PolyGlueData *)photo completion:(void (^)(PolyGlueData *_Nullable result, NSError *_Nullable error))completion {
    storedDeveloped = photo;
    // clang-format off
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        NSError *error = nil;
        NSMutableData *bytes = [[photo bytesWithError:&error] mutableCopy];

        if (bytes == nil) {
            completion(nil, error);
            return;
        }

        uint8_t *developed = bytes.mutableBytes;

        for (NSUInteger index = 0; index < bytes.length; index++) {
            developed[index] += 1;
        }

        PolyGlueData *result = [PolyGlueData dataWithBytesOfData:bytes error:&error];
        completion(result, error);
    });
    // clang-format on
}

// Keeps the shared photos of the proofs C++ passed after the operation ends, and answers on a global queue with the last proof mounted.
- (void)mount:(NSArray<TimelineProof *> *)proofs completion:(void (^)(TimelineProof *_Nullable result, NSError *_Nullable error))completion {
    NSMutableArray<PolyGlueData *> *photos = [NSMutableArray array];

    for (TimelineProof *proof in proofs) {
        [photos addObject:proof.photo];
    }

    storedKept = [storedKept arrayByAddingObjectsFromArray:photos];
    TimelineProof *last = proofs.lastObject;
    // clang-format off
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion(last == nil ? nil : [[TimelineProof alloc] initWithPhoto:last.photo caption:[last.caption stringByAppendingString:@" mounted"]], nil);
    });
    // clang-format on
}

// Streams new proofs and keeps their photos, so the checks can write each one once every item was released.
- (nullable PolyGlueStream<TimelineProof *> *)proofsWithError:(NSError *_Nullable *_Nullable)error {
    const uint8_t first[] = {1, 2};
    const uint8_t second[] = {3, 4, 5};
    PolyGlueData *firstPhoto = [PolyGlueData dataWithBytesOfData:[NSData dataWithBytes:first length:sizeof(first)] error:error];
    PolyGlueData *secondPhoto = [PolyGlueData dataWithBytesOfData:[NSData dataWithBytes:second length:sizeof(second)] error:error];

    if (firstPhoto == nil || secondPhoto == nil) {
        return nil;
    }

    NSArray<PolyGlueData *> *photos = @[firstPhoto, secondPhoto];
    storedStreamed = photos;
    __block NSUInteger index = 0;

    return [PolyGlueStream streamWithProducer:^(void (^deliver)(TimelineProof *, NSError *)) {
        TimelineProof *proof = index < photos.count ? [[TimelineProof alloc] initWithPhoto:photos[index] caption:[NSString stringWithFormat:@"proof %lu", (unsigned long)index]] : nil;
        index += 1;
        deliver(proof, nil);
    }];
}

- (nullable PolyGlueWeakRef<TimelineHost *> *)pickWatched:(TimelineWatch *)watch error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return watch.backup != nil ? watch.backup : watch.target;
}

- (nullable TimelineWatch *)redirect:(PolyGlueWeakRef<TimelineHost *> *)host watch:(TimelineWatch *)watch error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return [[TimelineWatch alloc] initWithName:[watch.name stringByAppendingString:@" redirected"] target:host backup:watch.target];
}

- (nullable NSArray<PolyGlueWeakRef<TimelineHost *> *> *)line:(NSArray<PolyGlueWeakRef<TimelineHost *> *> *)hosts error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return hosts.reverseObjectEnumerator.allObjects;
}

- (nullable NSDictionary<NSString *, PolyGlueWeakRef<TimelineHost *> *> *)rooms:(NSDictionary<NSString *, PolyGlueWeakRef<TimelineHost *> *> *)rooms error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    NSMutableDictionary<NSString *, PolyGlueWeakRef<TimelineHost *> *> *kept = [NSMutableDictionary dictionary];

    for (NSString *name in rooms) {
        if (name.length > 0 && [@"aeiou" containsString:[name substringToIndex:1]]) {
            kept[name] = rooms[name];
        }
    }

    return kept;
}

- (nullable PolyGlueResult *)first:(NSArray<PolyGlueWeakRef<TimelineHost *> *> *)hosts error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return hosts.count > 0 ? [PolyGlueResult success:hosts.firstObject] : [PolyGlueResult failure:@"nobody"];
}

- (nullable TimelineCrowd *)regroup:(TimelineCrowd *)crowd error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return [[TimelineCrowd alloc] initWithMembers:crowd.members.reverseObjectEnumerator.allObjects rooms:crowd.rooms lead:crowd.lead];
}

@end
