#import "objc-timeline-retoucher.h"

@implementation ObjcTimelineRetoucher {
    PolyGlueObjcData *storedPinned;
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

- (nullable PolyGlueObjcData *)pinned {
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

- (BOOL)pin:(PolyGlueObjcData *)photo error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    storedPinned = photo;
    return YES;
}

- (nullable PolyGlueObjcData *)print:(int32_t)size error:(NSError *_Nullable *_Nullable)error {
    NSMutableData *bytes = [NSMutableData dataWithLength:(NSUInteger)size];
    uint8_t *printed = bytes.mutableBytes;

    for (int32_t index = 0; index < size; index++) {
        printed[index] = (uint8_t)(7 + index);
    }

    return [PolyGlueObjcData dataWithBytesOfData:bytes error:error];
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

    PolyGlueObjcData *photo = [PolyGlueObjcData dataWithBytesOfData:bytes error:error];
    return photo == nil ? nil : [[TimelineProof alloc] initWithPhoto:photo caption:[proof.caption stringByAppendingString:@" framed"]];
}

// Keeps the shared photos C++ passed and answers with the extra photo first and the others reversed.
- (nullable NSArray<PolyGlueObjcData *> *)gather:(NSArray<PolyGlueObjcData *> *)photos extra:(PolyGlueObjcData *_Nullable)extra error:(NSError *_Nullable *_Nullable)error {
    storedKept = [storedKept arrayByAddingObjectsFromArray:photos];
    NSMutableArray<PolyGlueObjcData *> *gathered = [NSMutableArray array];

    if (extra != nil) {
        [gathered addObject:extra];
    }

    [gathered addObjectsFromArray:photos.reverseObjectEnumerator.allObjects];
    return gathered;
}

// Keeps the dusk photo C++ passed and answers with the dawn photo and a new noon photo.
- (nullable NSDictionary<NSString *, PolyGlueObjcData *> *)shelve:(NSDictionary<NSString *, PolyGlueObjcData *> *)album error:(NSError *_Nullable *_Nullable)error {
    if (album[@"dusk"] != nil) {
        storedKept = [storedKept arrayByAddingObject:album[@"dusk"]];
    }

    const uint8_t noon[] = {7};
    PolyGlueObjcData *noonPhoto = [PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:noon length:sizeof(noon)] error:error];

    if (noonPhoto == nil) {
        return nil;
    }

    NSMutableDictionary<NSString *, PolyGlueObjcData *> *shelved = [NSMutableDictionary dictionaryWithObject:noonPhoto forKey:@"noon"];
    shelved[@"dawn"] = album[@"dawn"];
    return shelved;
}

// Keeps the shared photo C++ passed and answers with a new photo twice as bright.
- (nullable TimelineDatarefStringResult *)choose:(PolyGlueObjcData *)photo error:(NSError *_Nullable *_Nullable)error {
    storedKept = [storedKept arrayByAddingObject:photo];
    NSMutableData *bytes = [[photo bytesWithError:error] mutableCopy];

    if (bytes == nil) {
        return nil;
    }

    uint8_t *doubled = bytes.mutableBytes;

    for (NSUInteger index = 0; index < bytes.length; index++) {
        doubled[index] *= 2;
    }

    PolyGlueObjcData *chosen = [PolyGlueObjcData dataWithBytesOfData:bytes error:error];
    return chosen == nil ? nil : [TimelineDatarefStringResult successWithValue:chosen];
}

// Answers on a global queue with the last host C++ passed.
- (nullable PolyGlueObjcStream<PolyGlueObjcWeakRef<TimelineHost *> *> *)members:(TimelineCrowd *)crowd error:(NSError *_Nullable *_Nullable)error {
    __block NSUInteger index = 0;

    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(PolyGlueObjcWeakRef<TimelineHost *> *_Nullable, NSError *_Nullable)) {
      deliver(index < crowd.members.count ? crowd.members[index++] : nil, nil);
    }];
}

- (nullable PolyGlueObjcStream<TimelineCrowd *> *)crowds:(TimelineCrowd *)crowd error:(NSError *_Nullable *_Nullable)error {
    __block BOOL sent = NO;
    TimelineCrowd *reversed = [[TimelineCrowd alloc] initWithMembers:crowd.members.reverseObjectEnumerator.allObjects rooms:crowd.rooms lead:crowd.lead];

    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(TimelineCrowd *_Nullable, NSError *_Nullable)) {
      deliver(sent ? nil : reversed, nil);
      sent = YES;
    }];
}

- (void)regroupLater:(PolyGlueObjcWeakRef<TimelineHost *> *)lead crowd:(TimelineCrowd *)crowd completion:(void (^)(TimelineCrowd *_Nullable result, NSError *_Nullable error))completion {
    // clang-format off
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion([[TimelineCrowd alloc] initWithMembers:crowd.members.reverseObjectEnumerator.allObjects rooms:crowd.rooms lead:[TimelineHostWeakStringResult successWithValue:lead]], nil);
    });
    // clang-format on
}

- (void)greet:(NSArray<TimelineHost *> *)hosts completion:(void (^)(TimelineHost *_Nullable result, NSError *_Nullable error))completion {
    // clang-format off
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion(hosts.lastObject, nil);
    });
    // clang-format on
}

// Keeps the shared photo C++ passed and answers on a global queue with a new photo one brighter.
- (void)develop:(PolyGlueObjcData *)photo completion:(void (^)(PolyGlueObjcData *_Nullable result, NSError *_Nullable error))completion {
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

        PolyGlueObjcData *result = [PolyGlueObjcData dataWithBytesOfData:bytes error:&error];
        completion(result, error);
    });
    // clang-format on
}

// Keeps the shared photos of the proofs C++ passed after the operation ends, and answers on a global queue with the last proof mounted.
- (void)mount:(NSArray<TimelineProof *> *)proofs completion:(void (^)(TimelineProof *_Nullable result, NSError *_Nullable error))completion {
    NSMutableArray<PolyGlueObjcData *> *photos = [NSMutableArray array];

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
- (nullable PolyGlueObjcStream<TimelineProof *> *)proofsWithError:(NSError *_Nullable *_Nullable)error {
    const uint8_t first[] = {1, 2};
    const uint8_t second[] = {3, 4, 5};
    PolyGlueObjcData *firstPhoto = [PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:first length:sizeof(first)] error:error];
    PolyGlueObjcData *secondPhoto = [PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:second length:sizeof(second)] error:error];

    if (firstPhoto == nil || secondPhoto == nil) {
        return nil;
    }

    NSArray<PolyGlueObjcData *> *photos = @[firstPhoto, secondPhoto];
    storedStreamed = photos;
    __block NSUInteger index = 0;

    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(TimelineProof *, NSError *)) {
        TimelineProof *proof = index < photos.count ? [[TimelineProof alloc] initWithPhoto:photos[index] caption:[NSString stringWithFormat:@"proof %lu", (unsigned long)index]] : nil;
        index += 1;
        deliver(proof, nil);
    }];
}

- (nullable PolyGlueObjcWeakRef<TimelineHost *> *)pickWatched:(TimelineWatch *)watch error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return watch.backup != nil ? watch.backup : watch.target;
}

- (nullable TimelineWatch *)redirect:(PolyGlueObjcWeakRef<TimelineHost *> *)host watch:(TimelineWatch *)watch error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return [[TimelineWatch alloc] initWithName:[watch.name stringByAppendingString:@" redirected"] target:host backup:watch.target];
}

- (nullable NSArray<PolyGlueObjcWeakRef<TimelineHost *> *> *)line:(NSArray<PolyGlueObjcWeakRef<TimelineHost *> *> *)hosts error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return hosts.reverseObjectEnumerator.allObjects;
}

- (nullable NSDictionary<NSString *, PolyGlueObjcWeakRef<TimelineHost *> *> *)rooms:(NSDictionary<NSString *, PolyGlueObjcWeakRef<TimelineHost *> *> *)rooms error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    NSMutableDictionary<NSString *, PolyGlueObjcWeakRef<TimelineHost *> *> *kept = [NSMutableDictionary dictionary];

    for (NSString *name in rooms) {
        if (name.length > 0 && [@"aeiou" containsString:[name substringToIndex:1]]) {
            kept[name] = rooms[name];
        }
    }

    return kept;
}

- (nullable TimelineHostWeakStringResult *)first:(NSArray<PolyGlueObjcWeakRef<TimelineHost *> *> *)hosts error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return hosts.count > 0 ? [TimelineHostWeakStringResult successWithValue:hosts.firstObject] : [TimelineHostWeakStringResult failureWithError:@"nobody"];
}

- (nullable TimelineCrowd *)regroup:(TimelineCrowd *)crowd error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return [[TimelineCrowd alloc] initWithMembers:crowd.members.reverseObjectEnumerator.allObjects rooms:crowd.rooms lead:crowd.lead];
}

@end
