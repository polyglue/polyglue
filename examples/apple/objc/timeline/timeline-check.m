#import "objc-timeline-guest.h"
#import "objc-timeline-retoucher.h"
#import "timeline-tags.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

static PolyGlueDate *date(NSInteger year, NSInteger month, NSInteger day) {
    PolyGlueDate *value = [PolyGlueDate dateWithYear:year month:month day:day];
    CHECK(value != nil);
    return value;
}

static void checkVariants(TimelineTimeline *timeline) {
    NSError *error = nil;
    TimelinePoint *point = [[TimelinePoint alloc] initWithX:1.5 y:-2.0];

    TimelineHost *ana = [timeline invite:@"Ana" error:&error];
    TimelineAdmission *seated = [timeline admit:[TimelineAdmission invited:ana] error:&error];
    CHECK(seated.tag == TimelineAdmissionTagSeated && seated.seated.seat == 7 && [[seated.seated.host nameWithError:&error] isEqualToString:@"Ana"]);
    TimelineAdmission *invited = [timeline admit:seated error:&error];
    TimelineAdmission *made = [timeline admit:[TimelineAdmission open] error:&error];
    CHECK(invited.tag == TimelineAdmissionTagInvited && [[invited.invited nameWithError:&error] isEqualToString:@"Ana"] && [[made.invited nameWithError:&error] isEqualToString:@"Bia"]);
    CHECK([[[timeline admit:[TimelineAdmission invited:[timeline invite:@"Rui" error:&error]] error:&error].seated.host nameWithError:&error] isEqualToString:@"Rui"]);

    TimelineAdmission *plus = [timeline admit:[TimelineAdmission group:@[ana, [timeline invite:@"Lia" error:&error]]] error:&error];
    TimelineAdmission *group = [timeline admit:plus error:&error];
    TimelineAdmission *alone = [timeline admit:[TimelineAdmission plus:nil] error:&error];
    TimelineAdmission *nobody = [timeline admit:[TimelineAdmission group:@[]] error:&error];
    CHECK(plus.tag == TimelineAdmissionTagPlus && [[plus.plus nameWithError:&error] isEqualToString:@"Lia"] && group.group.count == 2 && [[group.group[1] nameWithError:&error] isEqualToString:@"Bia"]);
    CHECK(alone.group.count == 1 && nobody.tag == TimelineAdmissionTagPlus && nobody.plus == nil);
    TimelineAdmission *tiers = [timeline admit:[TimelineAdmission board:@{@"front": ana}] error:&error];
    TimelineAdmission *board = [timeline admit:[TimelineAdmission tiers:@[@[ana], @[[timeline invite:@"Ola" error:&error]]]] error:&error];
    CHECK(tiers.tag == TimelineAdmissionTagTiers && [[tiers.tiers[0][0] nameWithError:&error] isEqualToString:@"Ana"] && board.board.count == 2 && [[board.board[@"1"] nameWithError:&error] isEqualToString:@"Ola"]);
    TimelineAdmission *picked = [timeline admit:[TimelineAdmission pick:[TimelineHostStringResult successWithValue:ana]] error:&error];
    TimelineAdmission *refused = [timeline admit:[TimelineAdmission pick:[TimelineHostStringResult failureWithError:@"late"]] error:&error];
    CHECK(picked.pick.isSuccess && [[picked.pick.value nameWithError:&error] isEqualToString:@"Ana"] && refused.pick != nil && !refused.pick.isSuccess && [refused.pick.error isEqualToString:@"late in C++"]);
    const uint8_t blobBytes[] = {5, 6};
    NSData *blobData = [NSData dataWithBytes:blobBytes length:sizeof(blobBytes)];
    TimelineAdmission *blob = [timeline admit:[TimelineAdmission blob:[PolyGlueObjcData dataWithBytesOfData:blobData error:&error]] error:&error];
    CHECK(blob.blob != nil && [[blob.blob bytesWithError:&error] isEqualToData:blobData]);

    TimelineEntry *count = [timeline echo:[TimelineEntry count:41] error:&error];
    CHECK(count.tag == TimelineEntryTagCount && count.count == 42 && count.note == nil && count.spot == nil);
    CHECK([[timeline echo:[TimelineEntry ratio:-0.75] error:&error] isEqual:[TimelineEntry ratio:-1.5]]);
    CHECK([[timeline echo:[TimelineEntry note:@"Olá"] error:&error].note isEqualToString:@"Olá!"]);
    CHECK([[timeline echo:[TimelineEntry spot:point] error:&error] isEqual:[TimelineEntry spot:[[TimelinePoint alloc] initWithX:-2.0 y:1.5]]]);
    CHECK([timeline echo:[TimelineEntry feeling:TimelineMoodCalm] error:&error].feeling == TimelineMoodBusy);
    CHECK([[timeline echo:[TimelineEntry maybe:@7] error:&error].maybe isEqualToNumber:@8]);

    TimelineEntry *absent = [timeline echo:[TimelineEntry maybe:nil] error:&error];
    CHECK(absent.tag == TimelineEntryTagMaybe && absent.maybe == nil);
    CHECK([[timeline echo:[TimelineEntry blank] error:&error] isEqual:[TimelineEntry count:0]]);
    CHECK(![[TimelineEntry count:1] isEqual:[TimelineEntry maybe:@1]]);
    CHECK([TimelineEntry note:@"a"].hash == [TimelineEntry note:@"a"].hash);

    TimelineFlag *level = [timeline flip:[TimelineFlag off] error:&error];
    CHECK(level.tag == TimelineFlagTagLevel && level.level == 1);
    TimelineFlag *weight = [timeline flip:[TimelineFlag level:3] error:&error];
    CHECK(weight.tag == TimelineFlagTagWeight && weight.weight == 1.5f && weight.level == 0);
    CHECK([[timeline flip:weight error:&error] isEqual:[TimelineFlag off]]);

    TimelineEntry *result = nil;
    CHECK([timeline maybe:nil result:&result error:&error] && [result.note isEqualToString:@"none"]);
    CHECK([timeline maybe:[TimelineEntry blank] result:&result error:&error] && result == nil);
    CHECK([timeline maybe:[TimelineEntry count:1] result:&result error:&error] && result.count == 2);
    CHECK(error == nil);

    CHECK([TimelineTags rejectsUnknownTags]);
}

static void checkDates(TimelineTimeline *timeline) {
    NSError *error = nil;
    CHECK(date(1970, 1, 1).daysSinceEpoch == 0 && date(1969, 12, 31).daysSinceEpoch == -1);
    CHECK(date(1, 1, 1).daysSinceEpoch == -719162 && date(9999, 12, 31).daysSinceEpoch == 2932896);
    CHECK([PolyGlueDate dateWithYear:2023 month:2 day:29] == nil && [PolyGlueDate dateWithYear:0 month:12 day:31] == nil && [PolyGlueDate dateWithYear:10000 month:1 day:1] == nil);
    CHECK([PolyGlueDate dateWithDaysSinceEpoch:-719163] == nil && [PolyGlueDate dateWithDaysSinceEpoch:2932897] == nil);

    PolyGlueDate *early = [PolyGlueDate dateWithDaysSinceEpoch:-719162];
    CHECK(early.year == 1 && early.month == 1 && early.day == 1);
    CHECK([[date(2024, 2, 29) description] isEqualToString:@"2024-02-29"]);
    CHECK([[PolyGlueDate dateWithDateComponents:date(1600, 2, 29).dateComponents] isEqual:date(1600, 2, 29)]);

    const uint8_t stamp[] = {0, 127, 255};
    const uint8_t seal[] = {1, 2};
    TimelineVoucher *voucher = [TimelineVoucher makeWithCode:@"spring" configure:nil];
    CHECK([voucher.day isEqual:date(2028, 2, 29)] && voucher.opens.microsecondsSinceEpoch == -1 && voucher.lasts.nanoseconds == 5400000000000);
    CHECK([voucher.stamp isEqualToData:[NSData dataWithBytes:stamp length:3]] && [voucher.seal isEqualToData:[NSData dataWithBytes:seal length:2]]);
    CHECK(voucher.expires.microsecondsSinceEpoch == 253402300799999999 && voucher.grace.nanoseconds == INT64_MIN);

    CHECK([[timeline nextDay:date(1969, 12, 31) error:&error] isEqual:date(1970, 1, 1)]);
    CHECK([[timeline nextDay:date(2024, 2, 28) error:&error] isEqual:date(2024, 2, 29)]);
    CHECK([[timeline nextDay:date(1, 1, 1) error:&error] isEqual:date(1, 1, 2)]);
    CHECK(error == nil);

    // C++ steps past 9999-12-31, so the result is outside the range a date may cross.
    CHECK([timeline nextDay:date(9999, 12, 31) error:&error] == nil && error.code == PolyGlueStatusInvalidDescriptor);
}

static void checkInstants(TimelineTimeline *timeline) {
    NSError *error = nil;
    PolyGlueTimestamp *origin = [PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:0];
    PolyGlueTimestamp *before = [PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:-1];

    CHECK([PolyGlueTimestamp timestampWithDate:[NSDate dateWithTimeIntervalSince1970:-0.0000015]].microsecondsSinceEpoch == -2);
    CHECK([PolyGlueTimestamp timestampWithDate:[NSDate dateWithTimeIntervalSince1970:1.25]].microsecondsSinceEpoch == 1250000);
    CHECK([PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:1250000].date.timeIntervalSince1970 == 1.25);
    CHECK([PolyGlueTimestamp timestampWithDate:[NSDate distantFuture]] != nil && [PolyGlueTimestamp timestampWithDate:[NSDate dateWithTimeIntervalSince1970:1e300]] == nil);

    CHECK([timeline shift:before by:[PolyGlueDuration durationWithNanoseconds:-1500] error:&error].microsecondsSinceEpoch == -3);
    CHECK([timeline shift:[PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:INT64_MIN + 2] by:[PolyGlueDuration durationWithNanoseconds:-1000] error:&error].microsecondsSinceEpoch == INT64_MIN + 1);
    CHECK([timeline span:before to:origin error:&error].nanoseconds == 1000);

    // A uuid keeps its 16 network-order bytes in both directions, and an invalid text form never becomes an NSUUID.
    NSUUID *low = [[NSUUID alloc] initWithUUIDString:@"00000000-0000-4000-8000-0000000000ff"];
    NSUUID *high = [[NSUUID alloc] initWithUUIDString:@"FF000000-0000-4000-8000-000000000001"];
    CHECK([[timeline newest:[NSSet setWithObjects:low, high, nil] latest:low error:&error] isEqual:high]);
    CHECK([[NSUUID alloc] initWithUUIDString:@"ff000000-0000-4000-8000-00000000000g"] == nil);
    CHECK([timeline span:origin to:[PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:1500000] error:&error].timeInterval == 1.5);
    CHECK(error == nil);

    CHECK([PolyGlueDuration durationWithTimeInterval:1.5].nanoseconds == 1500000000 && [PolyGlueDuration durationWithTimeInterval:-0.000000002].nanoseconds == -2);
    CHECK([PolyGlueDuration durationWithTimeInterval:1e19] == nil && [PolyGlueDuration durationWithTimeInterval:NAN] == nil);
    CHECK([[PolyGlueDuration durationWithNanoseconds:INT64_MIN] isEqual:[PolyGlueDuration durationWithNanoseconds:INT64_MIN]]);
}

static void checkRecords(TimelineTimeline *timeline) {
    NSError *error = nil;
    PolyGlueTimestamp *at = [PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:INT64_MAX - 1];
    PolyGlueDuration *took = [PolyGlueDuration durationWithNanoseconds:-4];
    TimelineEvent *event = [[TimelineEvent alloc] initWithDay:date(1969, 12, 31) at:at took:took entry:[TimelineEntry note:@"x"] later:nil];

    TimelineEvent *described = [timeline describe:event error:&error];
    CHECK([described.day isEqual:date(1970, 1, 1)] && described.at.microsecondsSinceEpoch == INT64_MAX && described.took.nanoseconds == -8);
    CHECK([described.entry.note isEqualToString:@"x!"] && [described.later isEqual:date(1969, 12, 31)]);
    CHECK([timeline describe:described error:&error].later == nil);

    TimelineEntry *visited = [timeline visit:[ObjcTimelineGuest new] event:event error:&error];
    CHECK(error == nil && [visited.note isEqualToString:@"1969-12-31 3 -4"]);
}

static TimelineSheet *sheet(double cell, id ratio, NSNumber *peak) {
    const int32_t values[] = {1, 2};
    TimelineInt32Array *row = [[TimelineInt32Array alloc] initWithValues:values count:2 error:nil];
    return [[TimelineSheet alloc] initWithOwner:@"ana" storedOwner:@"bia" cells:@[ @[ @1.5 ], @[ @(cell) ] ] ratios:@{@"a" : ratio} peak:peak grid:@[ row ]];
}

// Floats compare the same at any depth of a collection: every NaN is equal, and +0 differs from -0.
static void checkSheets(TimelineTimeline *timeline) {
    NSError *error = nil;
    TimelineSheet *first = sheet(NAN, @(0.0f), @(-0.0));
    TimelineSheet *copied = [timeline echoSheet:first error:&error];
    CHECK(error == nil && [copied.owner isEqualToString:@"ana"] && [copied.storedOwner isEqualToString:@"bia"]);
    CHECK(copied.grid.count == 1 && [copied.grid[0] valueAtIndex:1] == 2 && [copied isEqual:first] && copied.hash == first.hash);
    CHECK([sheet(-NAN, @(0.0f), @(-0.0)) isEqual:first] && sheet(-NAN, @(0.0f), @(-0.0)).hash == first.hash);
    CHECK(![sheet(0.0, @(0.0f), nil) isEqual:sheet(-0.0, @(0.0f), nil)] && ![sheet(1, @(0.0f), nil) isEqual:sheet(1, @(-0.0f), nil)]);
    CHECK(![sheet(1, @(1.0f), @(0.0)) isEqual:sheet(1, @(1.0f), @(-0.0))] && ![sheet(1, @(1.0f), nil) isEqual:sheet(1, [NSNull null], nil)]);

    TimelineReading *reading = [TimelineReading samples:@[ @(NAN), @(-0.0) ]];
    CHECK([[timeline echoReading:reading error:&error] isEqual:[TimelineReading samples:@[ @(-NAN), @(-0.0) ]]]);
    CHECK(![reading isEqual:[TimelineReading samples:@[ @(NAN), @(0.0) ]]] && ![reading isEqual:[TimelineReading missing:@"x"]]);
}

// Lists of dates, instants, durations, uuid values, sets and maps keep every element in order in both directions, and a list keeps duplicate ids.
static void checkAgenda(TimelineTimeline *timeline) {
    NSError *error = nil;
    NSUUID *low = [[NSUUID alloc] initWithUUIDString:@"00000000-0000-4000-8000-0000000000ff"];
    NSUUID *high = [[NSUUID alloc] initWithUUIDString:@"FF000000-0000-4000-8000-000000000001"];
    NSArray<PolyGlueTimestamp *> *starts = @[[PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:INT64_MIN], [PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:0]];
    NSArray<PolyGlueDuration *> *lengths = @[[PolyGlueDuration durationWithNanoseconds:-7]];
    TimelineAgenda *agenda = [[TimelineAgenda alloc] initWithDays:@[date(1, 1, 1), date(9999, 12, 31)] starts:starts lengths:lengths ids:@[low, high, low] groups:@[[NSSet setWithObject:@"oak"], [NSSet set]] tables:@[@{@"oak": @2}, @{}]];

    TimelineAgenda *direct = [timeline reverse:agenda error:&error];
    TimelineAgenda *planned = [timeline consult:[ObjcTimelineGuest new] agenda:agenda error:&error];
    CHECK(direct != nil && planned != nil && error == nil);

    for (TimelineAgenda *reversed in @[direct, planned]) {
        CHECK([reversed.days isEqualToArray:@[date(9999, 12, 31), date(1, 1, 1)]] && [reversed.starts isEqualToArray:@[starts[1], starts[0]]] && [reversed.lengths isEqualToArray:lengths]);
        CHECK([reversed.ids isEqualToArray:@[low, high, low]] && [reversed.groups isEqualToArray:@[[NSSet set], [NSSet setWithObject:@"oak"]]] && [reversed.tables isEqualToArray:@[@{}, @{@"oak": @2}]]);
    }

    // An element of the wrong class fails at the boundary instead of being read as a date.
    TimelineAgenda *wrong = [[TimelineAgenda alloc] initWithDays:(NSArray<PolyGlueDate *> *)@[lengths[0]] starts:@[] lengths:@[] ids:@[] groups:@[] tables:@[]];
    CHECK([timeline reverse:wrong error:&error] == nil && error.code == 1);
}

// Results cross inside records, optionals and lists, as parameters and back from an Objective-C guest.
// Reads one item of a stream, waiting up to ten seconds for its completion.
static id nextItem(PolyGlueObjcStream *stream, NSError **error) {
    __block id item = nil;
    __block NSError *failure = nil;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    [stream nextWithCompletion:^(id value, NSError *nextError) {
      item = value;
      failure = nextError;
      dispatch_semaphore_signal(done);
    }];
    CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
    *error = failure;
    return item;
}

static void checkVerdicts(TimelineTimeline *timeline) {
    NSError *error = nil;
    TimelinePoint *corner = [[TimelinePoint alloc] initWithX:3 y:4];
    NSArray<TimelineInt32MoodResult *> *history = @[[TimelineInt32MoodResult successWithValue:1], [TimelineInt32MoodResult failureWithError:TimelineMoodBusy]];
    TimelineVerdict *verdict = [[TimelineVerdict alloc] initWithPoints:[TimelineInt32MoodResult successWithValue:4] note:[TimelineStringPointResult failureWithError:corner] history:history pending:nil];

    TimelineVerdict *reviewed = [timeline review:verdict error:&error];
    CHECK(error == nil && [reviewed.points isEqual:[TimelineInt32MoodResult successWithValue:5]] && [reviewed.note isEqual:verdict.note] && reviewed.pending == nil);
    CHECK([reviewed.history isEqualToArray:@[history[1], history[0]]]);

    // A result that only an optional and a list hold crosses both ways.
    TimelineInt64MoodResult *step = [TimelineInt64MoodResult successWithValue:1LL << 40];
    TimelineInt64MoodResult *busy = [TimelineInt64MoodResult failureWithError:TimelineMoodBusy];
    CHECK([[timeline repeat:step error:&error] isEqualToArray:@[step, step]] && [[timeline repeat:busy error:&error] isEqualToArray:@[busy, busy]]);
    CHECK([[timeline repeat:nil error:&error] isEqualToArray:@[]] && error == nil);

    TimelineInt32MoodResult *picked = nil;
    CHECK([timeline pick:[TimelineInt32MoodResult successWithValue:3] result:&picked error:&error] && [picked isEqual:[TimelineInt32MoodResult successWithValue:6]]);
    CHECK([timeline pick:history[1] result:&picked error:&error] && [picked isEqual:history[1]]);
    CHECK([timeline pick:nil result:&picked error:&error] && picked == nil);

    CHECK([[timeline settle:[TimelineVoidPointResult success] error:&error] isEqualToString:@"done"]);
    CHECK([[timeline settle:[TimelineVoidPointResult failureWithError:corner] error:&error] isEqualToString:@"stopped at 3"]);

    TimelineVerdict *asked = [timeline ask:[ObjcTimelineGuest new] verdict:verdict error:&error];
    CHECK(error == nil && [asked.points isEqual:verdict.points] && [asked.history isEqualToArray:history] && [asked.pending isEqual:[TimelineVoidPointResult failureWithError:[[TimelinePoint alloc] initWithX:7 y:1]]]);

    // An Objective-C implementation reads and writes the views C++ lends it, keeps the DataRef it pins and hands C++ a DataRef.
    ObjcTimelineRetoucher *retoucher = [ObjcTimelineRetoucher new];
    CHECK([[timeline retouch:retoucher error:&error] isEqualToString:@"6:111213:78"]);
    const uint8_t brightened[] = {11, 12, 13};
    CHECK([[retoucher.pinned bytesWithError:&error] isEqualToData:[NSData dataWithBytes:brightened length:sizeof(brightened)]]);

    // An Objective-C implementation and block receive a DataRef inside a record, keep it and return a record with a new one.
    __block PolyGlueObjcData *mountedPhoto = nil;
    NSString *framed = [timeline frame:retoucher
                                 mount:^TimelineProof *_Nullable(TimelineProof *proof, NSError *_Nullable *_Nullable mountError) {
                                     mountedPhoto = proof.photo;
                                     const uint8_t mounted[] = {7};
                                     PolyGlueObjcData *photo = [PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:mounted length:sizeof(mounted)] error:mountError];
                                     return photo == nil ? nil : [[TimelineProof alloc] initWithPhoto:photo caption:[proof.caption stringByAppendingString:@" mounted"]];
                                 }
                                 error:&error];
    const uint8_t proofPhoto[] = {5, 6};
    NSData *expectedProof = [NSData dataWithBytes:proofPhoto length:sizeof(proofPhoto)];
    CHECK([framed isEqualToString:@"dawn framed:67|dusk mounted:7"] && [[retoucher.framed bytesWithError:&error] isEqualToData:expectedProof] && [[mountedPhoto bytesWithError:&error] isEqualToData:expectedProof]);

    // An Objective-C implementation receives and returns a DataRef inside a list, an optional and a result, and a caller passes and receives them.
    CHECK([[timeline collect:retoucher error:&error] isEqualToString:@"321|6"] && retoucher.kept.count == 3);
    const uint8_t dusk[] = {6};
    CHECK([[timeline catalog:retoucher error:&error] isEqualToString:@"dawn:5|noon:7"] && [[retoucher.kept.lastObject bytesWithError:&error] isEqualToData:[NSData dataWithBytes:dusk length:1]]);
    NSDictionary<NSString *, PolyGlueObjcData *> *album = [timeline albumOf:[PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:dusk length:1] error:&error] error:&error];
    CHECK(album.count == 1 && [[album[@"photo"] bytesWithError:&error] isEqualToData:[NSData dataWithBytes:dusk length:1]]);
    const uint8_t bundledFirst[] = {8};
    const uint8_t bundledExtra[] = {9};
    PolyGlueObjcData *bundledPhoto = [PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:bundledFirst length:1] error:&error];
    PolyGlueObjcData *bundledExtraPhoto = [PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:bundledExtra length:1] error:&error];
    NSArray<PolyGlueObjcData *> *bundled = [timeline bundlePhotos:[[TimelineProof alloc] initWithPhoto:bundledPhoto caption:@"dusk"] extra:bundledExtraPhoto error:&error];
    CHECK(bundled.count == 2 && [[bundled[0] bytesWithError:&error] isEqualToData:[NSData dataWithBytes:bundledFirst length:1]] && [[bundled[1] bytesWithError:&error] isEqualToData:[NSData dataWithBytes:bundledExtra length:1]]);
    TimelineDatarefStringResult *chosenPhoto = [timeline choosePhoto:bundledPhoto error:&error];
    TimelineDatarefStringResult *missing = [timeline choosePhoto:nil error:&error];
    CHECK(chosenPhoto.isSuccess && [[chosenPhoto.value bytesWithError:&error] isEqualToData:[NSData dataWithBytes:bundledFirst length:1]] && !missing.isSuccess && [missing.error isEqualToString:@"missing"]);

    // An async Objective-C implementation keeps the DataRef C++ passes and completes with a new one.
    const uint8_t kept[] = {5, 6};
    CHECK([[timeline mountWith:retoucher error:&error] isEqualToString:@"dusk mounted:89"]);

    // An Objective-C stream of proofs crosses to C++ and comes back, and each item holds its own photo.
    @autoreleasepool {
        PolyGlueObjcStream<TimelineProof *> *relayed = [timeline relayProofs:retoucher error:&error];
        NSMutableArray<NSString *> *captions = [NSMutableArray array];

        for (TimelineProof *proof = nextItem(relayed, &error); proof != nil; proof = nextItem(relayed, &error)) {
            [captions addObject:[NSString stringWithFormat:@"%@:%lu", proof.caption, (unsigned long)[proof.photo bytesWithError:&error].length]];
        }

        CHECK(error == nil && [[captions componentsJoinedByString:@","] isEqualToString:@"proof 0:2,proof 1:3"]);
    }

    // A PolyGlueObjcData is writable only while it is the sole owner of its bytes, so the writes prove the stream released every owner it held for its items.
    for (PolyGlueObjcData *photo in retoucher.streamed) {
        CHECK([photo writeBytes:^(uint8_t *bytes, NSUInteger length) { memset(bytes, 7, length); } error:&error]);
    }

    CHECK(retoucher.streamed.count == 2 && [[retoucher.streamed[1] bytesWithError:&error] isEqualToData:[NSData dataWithBytes:(const uint8_t[]){7, 7, 7} length:3]]);
    CHECK([[timeline developWith:retoucher error:&error] isEqualToString:@"67"] && [[retoucher.developed bytesWithError:&error] isEqualToData:[NSData dataWithBytes:kept length:sizeof(kept)]]);

    // An async C++ operation takes and returns a DataRef. Its completion arrives on a global queue, so the check waits with a semaphore.
    const uint8_t film[] = {1, 2, 3};
    const uint8_t developedFilm[] = {2, 3};
    dispatch_semaphore_t developedDone = dispatch_semaphore_create(0);
    __block NSData *developedBytes = nil;
    [timeline develop:[PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:film length:sizeof(film)] error:&error] completion:^(PolyGlueObjcData *_Nullable result, NSError *_Nullable developError) {
        developedBytes = developError == nil ? [result bytesWithError:nil] : nil;
        dispatch_semaphore_signal(developedDone);
    }];
    CHECK(dispatch_semaphore_wait(developedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && [developedBytes isEqualToData:[NSData dataWithBytes:developedFilm length:sizeof(developedFilm)]]);

    // DataRef values cross inside the records and lists of an async operation in both directions.
    const uint8_t noon[] = {4, 5, 6};
    const uint8_t noonSlice[] = {5, 6};
    dispatch_semaphore_t albumDone = dispatch_semaphore_create(0);
    __block NSArray<TimelineProof *> *proofs = nil;
    TimelineProof *noonProof = [[TimelineProof alloc] initWithPhoto:[PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:noon length:sizeof(noon)] error:&error] caption:@"noon"];
    [timeline album:noonProof completion:^(NSArray<TimelineProof *> *_Nullable result, NSError *_Nullable albumError) {
        proofs = albumError == nil ? result : nil;
        dispatch_semaphore_signal(albumDone);
    }];
    CHECK(dispatch_semaphore_wait(albumDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && proofs.count == 2 && [proofs[1].caption isEqualToString:@"noon copy"] && [[proofs[0].photo bytesWithError:&error] isEqualToData:[NSData dataWithBytes:noon length:sizeof(noon)]] && [[proofs[1].photo bytesWithError:&error] isEqualToData:[NSData dataWithBytes:noonSlice length:sizeof(noonSlice)]]);

    // Hosts cross inside the list and optional of an async operation in both directions.
    dispatch_semaphore_t seatedDone = dispatch_semaphore_create(0);
    __block NSString *seatedName = nil;
    __block int32_t seatedNumber = 0;
    NSArray<TimelinePass *> *passes = @[[[TimelinePass alloc] initWithHost:[timeline invite:@"Ana" error:&error] seat:1], [[TimelinePass alloc] initWithHost:[timeline invite:@"Rui" error:&error] seat:2]];
    [timeline seat:passes completion:^(TimelinePass *_Nullable result, NSError *_Nullable seatError) {
        seatedName = seatError == nil ? [result.host nameWithError:nil] : nil;
        seatedNumber = result.seat;
        dispatch_semaphore_signal(seatedDone);
    }];
    CHECK(dispatch_semaphore_wait(seatedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && [seatedName isEqualToString:@"Rui"] && seatedNumber == 2);
    CHECK([[timeline greetWith:retoucher error:&error] isEqualToString:@"Noa"]);

    // A static async C++ operation completes on a global queue, and a refused one fails with its status and message.
    dispatch_semaphore_t scheduledDone = dispatch_semaphore_create(0);
    __block NSString *scheduled = nil;
    [TimelineTimeline schedule:@"review" minutes:15 completion:^(NSString *_Nullable result, NSError *_Nullable scheduleError) {
        scheduled = scheduleError == nil ? result : nil;
        dispatch_semaphore_signal(scheduledDone);
    }];
    CHECK(dispatch_semaphore_wait(scheduledDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && [scheduled isEqualToString:@"review in 15 minutes"]);
    dispatch_semaphore_t refusedDone = dispatch_semaphore_create(0);
    __block NSError *refused = nil;
    [TimelineTimeline schedule:@"review" minutes:0 completion:^(NSString *_Nullable result, NSError *_Nullable scheduleError) {
        refused = result == nil ? scheduleError : nil;
        dispatch_semaphore_signal(refusedDone);
    }];
    CHECK(dispatch_semaphore_wait(refusedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && refused.code == PolyGlueStatusInvalidArgument && [refused.localizedDescription isEqualToString:@"minutes must be positive"]);

    // A block receives a mutable copy of the lent photo, which goes back to C++, keeps the shared negative and hands C++ a print.
    __block PolyGlueObjcData *negative = nil;
    NSString *tinted = [timeline tint:^PolyGlueObjcData *_Nullable(NSMutableData *photo, PolyGlueObjcData *shade, NSError *_Nullable *_Nullable tintError) {
        const uint8_t offset = ((const uint8_t *)[shade bytesWithError:tintError].bytes)[0];
        uint8_t *bytes = photo.mutableBytes;

        for (NSUInteger index = 0; index < photo.length; index++) {
            bytes[index] += offset;
        }

        negative = shade;
        const uint8_t print[] = {4, 2};
        return [PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:print length:sizeof(print)] error:tintError];
    } error:&error];
    const uint8_t shade[] = {9};
    CHECK([tinted isEqualToString:@"101112:42"] && [[negative bytesWithError:&error] isEqualToData:[NSData dataWithBytes:shade length:sizeof(shade)]]);

    // A history element of the wrong class fails at the boundary instead of being read as a result.
    TimelineVerdict *wrong = [[TimelineVerdict alloc] initWithPoints:verdict.points note:verdict.note history:(NSArray<TimelineInt32MoodResult *> *)@[corner] pending:nil];
    CHECK([timeline review:wrong error:&error] == nil && error.code == 1);
}

// Names the host a weak reference locks to, or nil once the host is gone.
static NSString *lockedName(PolyGlueObjcWeakRef<TimelineHost *> *weak) {
    NSError *error = nil;
    TimelineHost *host = [weak lockWithError:&error];
    CHECK(error == nil);
    return host == nil ? nil : [host nameWithError:&error];
}

static void checkWeakReferences(TimelineTimeline *timeline) {
    NSError *error = nil;
    PolyGlueObjcWeakRef<TimelineHost *> *weak = nil;
    PolyGlueObjcWeakRef<TimelineHost *> *other = nil;
    NSArray<PolyGlueObjcWeakRef<TimelineHost *> *> *roster = nil;
    TimelineHostWeakStringResult *occupant = nil;
    NSArray<TimelineCrowd *> *crowds = nil;
    __block PolyGlueObjcWeakRef<TimelineHost *> *noticed = nil;
    NSMutableArray<TimelineCrowd *> *later = [NSMutableArray array];
    NSMutableArray<PolyGlueObjcWeakRef<TimelineHost *> *> *streamed = [NSMutableArray array];
    NSMutableArray<TimelineCrowd *> *streamedCrowds = [NSMutableArray array];

    @autoreleasepool {
        TimelineHost *ana = [timeline invite:@"Ana" error:&error];
        TimelineHost *bia = [timeline invite:@"Bia" error:&error];
        weak = [[PolyGlueObjcWeakRef alloc] initWeakening:ana error:&error];
        other = [[PolyGlueObjcWeakRef alloc] initWeakening:bia error:&error];
        CHECK(error == nil && weak != nil && !weak.isEmpty && [lockedName(weak) isEqualToString:@"Ana"]);

        // C++ keeps the weak reference and returns its own copy, which still locks to the live host.
        CHECK([timeline remember:weak error:&error] && error == nil);
        CHECK([lockedName([timeline recallWithError:&error]) isEqualToString:@"Ana"]);

        // A watch crosses with its target and optional backup, and C++ marks its name.
        TimelineWatch *watched = [timeline rewatch:[[TimelineWatch alloc] initWithName:@"door" target:weak backup:other] error:&error];
        CHECK([watched.name isEqualToString:@"door!"] && [lockedName(watched.target) isEqualToString:@"Ana"] && [lockedName(watched.backup) isEqualToString:@"Bia"]);
        CHECK([timeline rewatch:[[TimelineWatch alloc] initWithName:@"gate" target:weak backup:nil] error:&error].backup == nil);

        // C++ hands the watch to the Objective-C retoucher, which picks the backup and redirects the watch to it.
        TimelineWatch *relayed = [timeline relayWatch:[ObjcTimelineRetoucher new] watch:[[TimelineWatch alloc] initWithName:@"hall" target:weak backup:other] error:&error];
        CHECK(error == nil && [relayed.name isEqualToString:@"hall redirected"] && [lockedName(relayed.target) isEqualToString:@"Bia"] && [lockedName(relayed.backup) isEqualToString:@"Ana"]);

        // A list, a map and a result of weak references cross into C++ and into the Objective-C retoucher, and every copy stays weak.
        roster = [timeline roster:[ObjcTimelineRetoucher new] hosts:@[weak, other] named:@{@"attic": weak, @"barn": other, @"oak": other} error:&error];
        NSMutableArray<NSString *> *names = [NSMutableArray array];

        for (PolyGlueObjcWeakRef<TimelineHost *> *host in roster) {
            [names addObject:lockedName(host) ?: @""];
        }

        CHECK(error == nil && [names isEqualToArray:@[@"Ana", @"Bia", @"Ana", @"Ana", @"Bia"]]);
        occupant = [timeline occupant:@{@"attic": weak} name:@"attic" error:&error];
        CHECK(error == nil && occupant.isSuccess && [lockedName(occupant.value) isEqualToString:@"Ana"]);
        TimelineHostWeakStringResult *missing = [timeline occupant:@{@"attic": weak} name:@"cellar" error:&error];
        CHECK(error == nil && !missing.isSuccess && [missing.error isEqualToString:@"cellar is empty"]);

        // A record carries weak references in a list, a map and a result, into C++ and into the Objective-C retoucher.
        TimelineCrowd *crowd = [[TimelineCrowd alloc] initWithMembers:@[weak, other] rooms:@{@"attic": weak} lead:[TimelineHostWeakStringResult successWithValue:other]];
        crowds = @[[timeline regroup:crowd error:&error], [timeline relayCrowd:[ObjcTimelineRetoucher new] crowd:crowd error:&error]];
        CHECK(error == nil);

        for (TimelineCrowd *regrouped in crowds) {
            CHECK([lockedName(regrouped.members[0]) isEqualToString:@"Bia"] && [lockedName(regrouped.members[1]) isEqualToString:@"Ana"] && [lockedName(regrouped.rooms[@"attic"]) isEqualToString:@"Ana"] && regrouped.lead.isSuccess && [lockedName(regrouped.lead.value) isEqualToString:@"Bia"]);
        }

        // Weak references cross async operations directly and inside records, into C++ and into the async operation of the Objective-C retoucher.
        dispatch_semaphore_t noticedDone = dispatch_semaphore_create(0);
        [timeline noticeLater:weak completion:^(PolyGlueObjcWeakRef<TimelineHost *> *_Nullable result, NSError *_Nullable laterError) {
            noticed = laterError == nil ? result : nil;
            dispatch_semaphore_signal(noticedDone);
        }];
        CHECK(dispatch_semaphore_wait(noticedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && [lockedName(noticed) isEqualToString:@"Ana"]);
        dispatch_semaphore_t regroupedDone = dispatch_semaphore_create(0);
        void (^collect)(TimelineCrowd *_Nullable, NSError *_Nullable) = ^(TimelineCrowd *_Nullable result, NSError *_Nullable laterError) {
            if (laterError == nil && result != nil) {
                [later addObject:result];
            }

            dispatch_semaphore_signal(regroupedDone);
        };
        [timeline regroupLater:weak crowd:crowd completion:collect];
        CHECK(dispatch_semaphore_wait(regroupedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
        [timeline relayLater:[ObjcTimelineRetoucher new] lead:weak crowd:crowd completion:collect];
        CHECK(dispatch_semaphore_wait(regroupedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && later.count == 2);

        for (TimelineCrowd *regrouped in later) {
            CHECK([lockedName(regrouped.members[0]) isEqualToString:@"Bia"] && [lockedName(regrouped.members[1]) isEqualToString:@"Ana"] && [lockedName(regrouped.rooms[@"attic"]) isEqualToString:@"Ana"] && regrouped.lead.isSuccess && [lockedName(regrouped.lead.value) isEqualToString:@"Ana"]);
        }

        // Weak references cross streams directly and inside records, from C++ and from the streams of the Objective-C retoucher through C++.
        for (PolyGlueObjcStream *stream in @[[timeline members:crowd error:&error], [timeline relayMembers:[ObjcTimelineRetoucher new] crowd:crowd error:&error], [timeline crowds:crowd error:&error], [timeline relayCrowds:[ObjcTimelineRetoucher new] crowd:crowd error:&error]]) {
            for (id item = nextItem(stream, &error); item != nil; item = nextItem(stream, &error)) {
                if ([item isKindOfClass:[TimelineCrowd class]]) {
                    [streamedCrowds addObject:item];
                    continue;
                }

                [streamed addObject:item];
            }
        }

        NSMutableArray<NSString *> *streamedNames = [NSMutableArray array];

        for (PolyGlueObjcWeakRef<TimelineHost *> *member in streamed) {
            [streamedNames addObject:lockedName(member) ?: @""];
        }

        for (TimelineCrowd *item in streamedCrowds) {
            [streamedNames addObject:[NSString stringWithFormat:@"%@+%@", lockedName(item.members[0]), lockedName(item.members[1])]];
        }

        CHECK(error == nil && [streamedNames isEqualToArray:@[@"Ana", @"Bia", @"Ana", @"Bia", @"Ana+Bia", @"Ana+Bia", @"Bia+Ana"]]);
    }

    // Once the last strong owner has gone, every weak copy locks to nil, including the one C++ keeps.
    CHECK(lockedName(weak) == nil && lockedName(other) == nil);
    for (PolyGlueObjcWeakRef<TimelineHost *> *member in streamed) {
        CHECK(lockedName(member) == nil);
    }

    for (TimelineCrowd *regrouped in [[crowds arrayByAddingObjectsFromArray:later] arrayByAddingObjectsFromArray:streamedCrowds]) {
        CHECK(lockedName(regrouped.members[0]) == nil && lockedName(regrouped.members[1]) == nil && lockedName(regrouped.rooms[@"attic"]) == nil);
    }

    CHECK(lockedName(noticed) == nil);
    CHECK(roster.count == 5 && lockedName(roster[0]) == nil && lockedName(roster[1]) == nil && lockedName(occupant.value) == nil);
    CHECK(lockedName([timeline recallWithError:&error]) == nil && error == nil);

    // An Objective-C implementation has no native owner to weaken.
    CHECK([[PolyGlueObjcWeakRef alloc] initWeakening:[ObjcTimelineRetoucher new] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
}

// Closing Objective-C ends every weak reference it still holds, and a later use attaches it again.
static void checkClosedReferences(void) {
    NSError *error = nil;
    TimelineTimeline *timeline = [TimelineTimeline createWithError:&error];
    TimelineHost *ana = [timeline invite:@"Ana" error:&error];
    PolyGlueObjcWeakRef<TimelineHost *> *weak = [[PolyGlueObjcWeakRef alloc] initWeakening:ana error:&error];
    CHECK([lockedName(weak) isEqualToString:@"Ana"] && [PolyGlueObjcHost closeWithTimeoutMilliseconds:5000 error:&error] && error == nil);

    CHECK([weak lockWithError:&error] == nil && error.code == PolyGlueStatusClosedAttachment);
    error = nil;
    CHECK([[PolyGlueObjcWeakRef alloc] initWeakening:ana error:&error] == nil && error.code == PolyGlueStatusClosedAttachment);
    error = nil;
    CHECK([ana nameWithError:&error] == nil && error.code == PolyGlueStatusClosedAttachment);
    error = nil;
    CHECK(![timeline remember:weak error:&error] && error.code == PolyGlueStatusClosedAttachment);

    error = nil;
    TimelineTimeline *later = [TimelineTimeline createWithError:&error];
    CHECK([[[later invite:@"Bia" error:&error] nameWithError:&error] isEqualToString:@"Bia"] && error == nil);
    CHECK([ana nameWithError:&error] == nil && error.code == PolyGlueStatusClosedAttachment);
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        TimelineTimeline *timeline = [TimelineTimeline createWithError:&error];
        CHECK(timeline != nil && error == nil);
        checkVariants(timeline);
        checkDates(timeline);
        checkInstants(timeline);
        checkRecords(timeline);
        checkSheets(timeline);
        checkAgenda(timeline);
        checkVerdicts(timeline);
        checkWeakReferences(timeline);
        checkClosedReferences();
        printf("Objective-C variants and time passed in time zone %s\n", [NSTimeZone localTimeZone].name.UTF8String);
    }

    return 0;
}
