#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// Feeds the generated conversions a tag that native code never declared.
@interface TimelineTags : NSObject
+ (BOOL)rejectsUnknownTags;
@end

NS_ASSUME_NONNULL_END
