#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Owns one reference to shared native bytes. Keeping or passing it never copies the bytes, and reading or writing happens only inside a block while a lease pins them.
NS_SWIFT_NAME(ObjcData)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcData : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// New zero-filled storage of the given length.
+ (nullable instancetype)dataWithLength:(NSUInteger)length error:(NSError **)error NS_SWIFT_NAME(init(length:));
/// An explicit snapshot of the bytes. The runtime counts it as one copy.
+ (nullable instancetype)dataWithBytesOfData:(NSData *)data error:(NSError **)error NS_SWIFT_NAME(init(bytesOf:));
/// The copies the runtime has made since the process started, and their total size in bytes.
+ (void)getCopies:(uint64_t *)copies bytes:(uint64_t *)bytes NS_SWIFT_NAME(copyCount(copies:bytes:));
/// The number of bytes, or 0 when the reference can no longer be read.
@property (nonatomic, readonly) NSUInteger length;
/// A reference to a range of the same storage, so the bytes are not copied.
- (nullable instancetype)sliceWithOffset:(NSUInteger)offset length:(NSUInteger)length error:(NSError **)error NS_SWIFT_NAME(slice(offset:length:));
/// Reads the bytes in place. The pointer is valid only inside the block.
- (BOOL)readBytes:(void(NS_NOESCAPE ^)(const uint8_t *bytes, NSUInteger length))reader error:(NSError **)error;
/// Writes the bytes in place under an exclusive lease. The pointer is valid only inside the block.
- (BOOL)writeBytes:(void(NS_NOESCAPE ^)(uint8_t *bytes, NSUInteger length))writer error:(NSError **)error;
/// An explicit copy of the bytes into independent NSData.
- (nullable NSData *)bytesWithError:(NSError **)error;
@end

NS_ASSUME_NONNULL_END
