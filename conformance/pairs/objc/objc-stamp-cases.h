#import <Foundation/Foundation.h>
#import <polyglue/objc-time.h>
#import "objc-table.h"
#import "pairs-objc.h"

NS_ASSUME_NONNULL_BEGIN

/// The dates, times, identifiers, enums and flags of Objective-C.
@interface ObjcStampCases : NSObject

+ (ObjcTable<PolyGlueDate *> *)dates;
+ (ObjcTable<PolyGlueTimestamp *> *)timestamps;
+ (ObjcTable<PolyGlueDuration *> *)durations;
+ (ObjcTable<NSUUID *> *)uuids;
+ (ObjcTable<NSNumber *> *)levels;
+ (ObjcTable<NSNumber *> *)accesses;
+ (ObjcTable<PairsBadge *> *)badges;

@end

NS_ASSUME_NONNULL_END
