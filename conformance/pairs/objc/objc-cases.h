#import <Foundation/Foundation.h>
#import "objc-table.h"

NS_ASSUME_NONNULL_BEGIN

/// The case values of Objective-C, written apart from those of every other host.
@interface ObjcCases : NSObject

+ (ObjcTable<NSNumber *> *)booleans;
+ (ObjcTable<NSNumber *> *)int8;
+ (ObjcTable<NSNumber *> *)int16;
+ (ObjcTable<NSNumber *> *)int32;
+ (ObjcTable<NSNumber *> *)int64;
+ (ObjcTable<NSNumber *> *)uint8;
+ (ObjcTable<NSNumber *> *)uint16;
+ (ObjcTable<NSNumber *> *)uint32;
+ (ObjcTable<NSNumber *> *)uint64;
+ (ObjcTable<NSNumber *> *)float32;
+ (ObjcTable<NSNumber *> *)float64;
+ (ObjcTable<NSString *> *)texts;
+ (ObjcTable<NSData *> *)bytes;

/// Text with a surrogate that has no pair, which NSString can hold and UTF-8 cannot.
+ (NSString *)malformedText;

@end

NS_ASSUME_NONNULL_END
