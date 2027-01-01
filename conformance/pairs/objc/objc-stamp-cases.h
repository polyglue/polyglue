#import "pairs-badge.h"
#import <Foundation/Foundation.h>
#import "objc-table.h"

NS_ASSUME_NONNULL_BEGIN

/// The dates, times, identifiers, enums and flags of Objective-C.
@interface ObjcStampCases : NSObject

+ (ObjcTable<NSDateComponents *> *)dates;
+ (ObjcTable<NSDateComponents *> *)times;
+ (ObjcTable<NSDate *> *)timestamps;
+ (ObjcTable<NSNumber *> *)durations;
+ (ObjcTable<NSUUID *> *)uuids;
+ (ObjcTable<NSNumber *> *)levels;
+ (ObjcTable<NSNumber *> *)accesses;
+ (ObjcTable<PairsBadge *> *)badges;
/// The day after the last date an IDL date can hold.
+ (NSDateComponents *)distantDate;

@end

NS_ASSUME_NONNULL_END
