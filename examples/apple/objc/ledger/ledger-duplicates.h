#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// Feeds the generated conversions native containers that no checked C boundary would pass.
@interface LedgerDuplicates : NSObject
+ (BOOL)rejectsDuplicateKeys;
+ (BOOL)rejectsUndeclaredTiers;
@end

NS_ASSUME_NONNULL_END
