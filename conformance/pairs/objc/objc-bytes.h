#import <Foundation/Foundation.h>
#import <polyglue/objc-data.h>

NS_ASSUME_NONNULL_BEGIN

/// Bytes that count up from the first one, and their sum.
@interface ObjcBytes : NSObject

+ (NSData *)from:(int32_t)first size:(int32_t)size;
+ (nullable PolyGlueObjcData *)create:(int32_t)first size:(int32_t)size error:(NSError *_Nullable *_Nullable)error;
+ (BOOL)write:(NSData *)bytes to:(PolyGlueObjcData *)data error:(NSError *_Nullable *_Nullable)error;
+ (BOOL)are:(nullable PolyGlueObjcData *)data from:(int32_t)first size:(int32_t)size;
+ (uint32_t)sum:(NSData *)bytes;

@end

NS_ASSUME_NONNULL_END
