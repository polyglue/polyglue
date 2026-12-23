#import "objc-buffer-consumer.h"

#import <polyglue/objc-data.h>
#import <polyglue/objc-status.h>
#import "objc-answer.h"
#import "objc-bytes.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcBufferConsumer ()

@property(nonatomic, readonly) id<PairsBufferPartner> partner;
@property(nonatomic, readonly) ObjcRecorder *recorder;

@end

@implementation ObjcBufferConsumer

- (instancetype)initWithPartner:(id<PairsBufferPartner>)partner recorder:(ObjcRecorder *)recorder {
    self = [super init];

    if (self != nil) {
        _partner = partner;
        _recorder = recorder;
    }

    return self;
}

- (void)verify {
    [self verifyViews];
    [self verifyRetention];
    [self verifyCopies];
    [self verifyRelease];
}

// Objective-C lends the memory of its own data. A copy made before the call keeps its bytes.
- (void)verifyViews {
    NSMutableData *data = [[ObjcBytes from:3 size:100] mutableCopy];
    uint32_t sum = 0;
    BOOL old = YES;
    [self requireBorrowed:[self.partner checksum:data result:&sum error:NULL] && sum == 5250 id:@"data-view.scoped-view"];
    [self requireBorrowed:[self.partner readsOldViewWithResult:&old error:NULL] && !old id:@"data-view.rejected-escape"];
    NSData *copy = [data copy];
    const BOOL first = [self.partner advance:data error:NULL] && [data isEqualToData:[ObjcBytes from:4 size:100]] && [copy isEqualToData:[ObjcBytes from:3 size:100]];
    const BOOL second = [self.partner advance:data error:NULL] && [data isEqualToData:[ObjcBytes from:5 size:100]];
    [self requireBorrowed:first && second id:@"mutable-data-view.mutation-exclusivity"];
}

// The call takes its own reference, so the caller releases the bytes while it runs.
- (void)verifyRetention {
    ObjcAnswer *answer = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      @autoreleasepool {
          [self.partner sumWhenOpen:[ObjcBytes create:3 size:100 error:NULL]
                         completion:^(uint32_t result, NSError *error) {
                           done(@(result), error);
                         }];
      }

      [self.partner openWithError:NULL];
    }];
    [self requireOwned:[answer.value isEqual:@5250] && answer.error == nil id:@"async-retention"];
    const BOOL kept = [self.partner keepSlice:[ObjcBytes create:3 size:100 error:NULL] offset:10 length:20 error:NULL];
    [self requireOwned:kept && [ObjcBytes are:[self.partner keptWithError:NULL] from:13 size:20] id:@"retained-slice"];
    [self requireOwned:[self.partner dropWithError:NULL] id:nil];
}

- (void)verifyCopies {
    PolyGlueObjcData *data = [ObjcBytes create:3 size:100 error:NULL];
    const uint64_t before = [self copies];
    const BOOL kept = [self.partner keep:data error:NULL];
    PolyGlueObjcData *returned = [self.partner keptWithError:NULL];
    const uint64_t shared = [self copies];
    PolyGlueObjcData *copy = [PolyGlueObjcData dataWithBytesOfData:[ObjcBytes from:7 size:3] error:NULL];
    const uint64_t after = [self copies];
    const BOOL counted = kept && shared == before && after == before + 1;
    [self requireOwned:counted && [ObjcBytes are:returned from:3 size:100] && [ObjcBytes are:copy from:7 size:3] id:@"copy-count"];
    [self requireOwned:[self.partner dropWithError:NULL] id:nil];
}

// The pools let go of every reference that a call left behind, so only the partner and this method count.
- (void)verifyRelease {
    PolyGlueObjcData *created = [self.partner create:40 size:16 error:NULL];
    PolyGlueObjcData *data = [ObjcBytes create:3 size:100 error:NULL];
    __block NSInteger shared = PolyGlueStatusOk;
    BOOL dropped = NO;

    @autoreleasepool {
        [self.partner keep:data error:NULL];
        shared = [ObjcRecorder failure:^BOOL(NSError **error) {
          return [ObjcBytes write:[ObjcBytes from:60 size:100] to:data error:error];
        }];
        dropped = [self.partner dropWithError:NULL];
    }

    const BOOL written = [ObjcBytes write:[ObjcBytes from:60 size:100] to:data error:NULL];
    const BOOL released = dropped && shared == PolyGlueStatusInvalidState && written;
    [self requireOwned:released && [ObjcBytes are:created from:40 size:16] && [ObjcBytes are:data from:60 size:100] id:@"owner-release"];
    const int32_t before = [self freed];

    @autoreleasepool {
        [self.partner keep:[PairsRoster trackedDataWithError:NULL] error:NULL];
    }

    const BOOL held = [self freed] == before;

    @autoreleasepool {
        [self.partner dropWithError:NULL];
    }

    [self requireOwned:held && [self freed] == before + 1 id:@"teardown"];
}

- (uint64_t)copies {
    uint64_t copies = 0;
    uint64_t bytes = 0;
    [PolyGlueObjcData getCopies:&copies bytes:&bytes];
    return copies;
}

- (int32_t)freed {
    int32_t count = -1;
    [PairsRoster freedCountWithResult:&count error:NULL];
    return count;
}

- (void)requireBorrowed:(BOOL)condition id:(NSString *)name {
    [self.recorder require:condition id:[@"buffers." stringByAppendingString:name] usage:@"borrowed-data"];
}

// A check without a name is no case of its own.
- (void)requireOwned:(BOOL)condition id:(nullable NSString *)name {
    [self.recorder require:condition id:name == nil ? @"" : [@"buffers.data-ref." stringByAppendingString:name] usage:@"owned-data"];
}

@end

NS_ASSUME_NONNULL_END
