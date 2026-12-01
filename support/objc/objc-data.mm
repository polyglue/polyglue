#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-data-private.h>
#include <polyglue/service.h>

@implementation PolyGlueObjcData {
    polyglue_token storedToken;
}

- (instancetype)initTakingToken:(polyglue_token)token {
    self = [super init];
    if (self != nil) {
        storedToken = token;
    }

    return self;
}

+ (instancetype)dataWithLength:(NSUInteger)length error:(NSError**)error {
    polyglue_token context{};
    polyglue_token owner{};

    if (!polyglue::ObjcBridge::check(polyglue_runtime_context(&context), error) || !polyglue::ObjcBridge::check(polyglue_data_allocate(context, length, &owner), error)) {
        return nil;
    }

    return [[PolyGlueObjcData alloc] initTakingToken:owner];
}

+ (instancetype)dataWithBytesOfData:(NSData*)data error:(NSError**)error {
    polyglue_token context{};
    polyglue_token owner{};
    const polyglue_bytes_view view{static_cast<const uint8_t*>(data.bytes), data.length};

    if (!polyglue::ObjcBridge::check(polyglue_runtime_context(&context), error) || !polyglue::ObjcBridge::check(polyglue_data_copy(context, view, &owner), error)) {
        return nil;
    }

    return [[PolyGlueObjcData alloc] initTakingToken:owner];
}

+ (void)getCopies:(uint64_t*)copies bytes:(uint64_t*)bytes {
    polyglue_data_copy_count(copies, bytes);
}

- (polyglue_token)token {
    return storedToken;
}

- (NSUInteger)length {
    uint64_t size = 0;
    return polyglue_data_size(storedToken, &size) == POLYGLUE_OK ? static_cast<NSUInteger>(size) : 0;
}

- (instancetype)sliceWithOffset:(NSUInteger)offset length:(NSUInteger)length error:(NSError**)error {
    polyglue_token slice{};

    if (!polyglue::ObjcBridge::check(polyglue_data_slice(storedToken, offset, length, &slice), error)) {
        return nil;
    }

    return [[PolyGlueObjcData alloc] initTakingToken:slice];
}

- (BOOL)readBytes:(void(NS_NOESCAPE ^)(const uint8_t*, NSUInteger))reader error:(NSError**)error {
    return polyglue::ObjcBridge::check(polyglue_data_read(storedToken, polyglue::ObjcData::read, (__bridge void*)reader), error);
}

- (BOOL)writeBytes:(void(NS_NOESCAPE ^)(uint8_t*, NSUInteger))writer error:(NSError**)error {
    return polyglue::ObjcBridge::check(polyglue_data_write(storedToken, polyglue::ObjcData::write, (__bridge void*)writer), error);
}

- (NSData*)bytesWithError:(NSError**)error {
    __block NSData* copied = nil;

    if (![self readBytes:^(const uint8_t* bytes, NSUInteger length) { copied = [NSData dataWithBytes:bytes length:length]; } error:error]) {
        return nil;
    }

    return copied;
}

- (void)dealloc {
    (void)polyglue_data_release(storedToken);
}

@end

namespace polyglue {

PolyGlueObjcData* ObjcData::retain(polyglue_token token) {
    polyglue_token retained{};

    if (polyglue_data_retain(token, &retained) != POLYGLUE_OK) {
        return nil;
    }

    return [[PolyGlueObjcData alloc] initTakingToken:retained];
}

PolyGlueObjcData* ObjcData::adopt(polyglue_token token) {
    return [[PolyGlueObjcData alloc] initTakingToken:token];
}

// A block runs inside the runtime's lease. The C reader calls back with the cookie, so the block never escapes the call.
polyglue_status POLYGLUE_CALL ObjcData::read(void* cookie, polyglue_bytes_view view) {
    const auto reader = (__bridge void (^)(const uint8_t*, NSUInteger))cookie;
    reader(view.data, static_cast<NSUInteger>(view.size));
    return POLYGLUE_OK;
}

polyglue_status POLYGLUE_CALL ObjcData::write(void* cookie, polyglue_mutable_bytes_view view) {
    const auto writer = (__bridge void (^)(uint8_t*, NSUInteger))cookie;
    writer(view.data, static_cast<NSUInteger>(view.size));
    return POLYGLUE_OK;
}

}  // namespace polyglue
