#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-data-private.h>
#include <cstring>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service.h>

@implementation PolyGlueObjcData {
    polyglue::abi::Token storedToken;
}

- (instancetype)initTakingToken:(polyglue::abi::Token)token {
    self = [super init];
    if (self != nil) {
        storedToken = token;
    }

    return self;
}

+ (instancetype)dataWithLength:(NSUInteger)length error:(NSError**)error {
    polyglue::abi::Token context{};
    polyglue::abi::Token owner{};

    if (!polyglue::ObjcBridge::check(polyglue_runtime_context(&context, nullptr), error) || !polyglue::ObjcBridge::check(polyglue_data_allocate(context, length, &owner, nullptr), error)) {
        return nil;
    }

    return [[PolyGlueObjcData alloc] initTakingToken:owner];
}

+ (instancetype)dataWithBytesOfData:(NSData*)data error:(NSError**)error {
    polyglue::abi::Token context{};
    polyglue::abi::Token owner{};
    const polyglue::abi::BytesView view{static_cast<const uint8_t*>(data.bytes), data.length};

    if (!polyglue::ObjcBridge::check(polyglue_runtime_context(&context, nullptr), error) || !polyglue::ObjcBridge::check(polyglue_data_copy(context, view, &owner, nullptr), error)) {
        return nil;
    }

    return [[PolyGlueObjcData alloc] initTakingToken:owner];
}

+ (void)getCopies:(uint64_t*)copies bytes:(uint64_t*)bytes {
    polyglue_data_copy_count(copies, bytes);
}

- (polyglue::abi::Token)token {
    return storedToken;
}

- (NSUInteger)length {
    uint64_t size = 0;
    return polyglue_data_size(storedToken, &size, nullptr) == polyglue::Status::Ok ? static_cast<NSUInteger>(size) : 0;
}

- (instancetype)sliceWithOffset:(NSUInteger)offset length:(NSUInteger)length error:(NSError**)error {
    polyglue::abi::Token slice{};

    if (!polyglue::ObjcBridge::check(polyglue_data_slice(storedToken, offset, length, &slice, nullptr), error)) {
        return nil;
    }

    return [[PolyGlueObjcData alloc] initTakingToken:slice];
}

- (BOOL)readBytes:(void(NS_NOESCAPE ^)(const uint8_t*, NSUInteger))reader error:(NSError**)error {
    return polyglue::ObjcBridge::check(polyglue_data_read(storedToken, polyglue::ObjcData::read, (__bridge void*)reader, nullptr), error);
}

- (BOOL)writeBytes:(void(NS_NOESCAPE ^)(uint8_t*, NSUInteger))writer error:(NSError**)error {
    return polyglue::ObjcBridge::check(polyglue_data_write(storedToken, polyglue::ObjcData::write, (__bridge void*)writer, nullptr), error);
}

- (NSData*)bytesWithError:(NSError**)error {
    __block NSData* copied = nil;

    if (![self
            readBytes:^(const uint8_t* bytes, NSUInteger length) {
              copied = [NSData dataWithBytes:bytes length:length];
            }
                error:error]) {
        return nil;
    }

    return copied;
}

- (void)dealloc {
    (void)polyglue_data_release(storedToken, nullptr);
}

@end

namespace polyglue {

PolyGlueObjcData* ObjcData::retain(abi::Token token) {
    abi::Token retained{};

    if (polyglue_data_retain(token, &retained, nullptr) != Status::Ok) {
        return nil;
    }

    return [[PolyGlueObjcData alloc] initTakingToken:retained];
}

NSData* ObjcData::copy(abi::BytesView view) {
    if (view.size != 0 && view.data == nullptr) {
        throw RuntimeError(Status::InvalidArgument);
    }

    return [NSData dataWithBytes:view.data length:static_cast<NSUInteger>(view.size)];
}

NSMutableData* ObjcData::copy(abi::MutableBytesView view) {
    if (view.size != 0 && view.data == nullptr) {
        throw RuntimeError(Status::InvalidArgument);
    }

    return [NSMutableData dataWithBytes:view.data length:static_cast<NSUInteger>(view.size)];
}

void ObjcData::writeBack(NSData* value, abi::MutableBytesView view) {
    if (value.length != view.size) {
        throw RuntimeError(Status::InvalidArgument);
    }

    if (value.length != 0) {
        std::memcpy(view.data, value.bytes, value.length);
    }
}

PolyGlueObjcData* ObjcData::adopt(abi::Token token) {
    return [[PolyGlueObjcData alloc] initTakingToken:token];
}

// A block runs inside the runtime's lease. The C reader calls back with the cookie, so the block never escapes the call.
abi::Status POLYGLUE_CALL ObjcData::read(void* cookie, abi::BytesView view) {
    const auto reader = (__bridge void (^)(const uint8_t*, NSUInteger))cookie;
    reader(view.data, static_cast<NSUInteger>(view.size));
    return Status::Ok;
}

abi::Status POLYGLUE_CALL ObjcData::write(void* cookie, abi::MutableBytesView view) {
    const auto writer = (__bridge void (^)(uint8_t*, NSUInteger))cookie;
    writer(view.data, static_cast<NSUInteger>(view.size));
    return Status::Ok;
}

}  // namespace polyglue
