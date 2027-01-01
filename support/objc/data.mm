#include <polyglue/objc/data-access.hpp>
#include <polyglue/objc/data-reference.hpp>
#include <polyglue/objc/failures.hpp>
#include <polyglue/objc/values.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <utility>

using polyglue::abi::BytesView;
using polyglue::abi::MutableBytesView;
using polyglue::detail::DataOwner;
using polyglue::objc::DataAccess;
using polyglue::objc::Failures;

typedef polyglue::abi::Status (^PolyGlueDataSource)(polyglue::abi::Token *owner, polyglue::abi::ErrorDetails **details);

@implementation PolyGlueData {
    DataOwner storedOwner;
}

+ (instancetype)dataWithLength:(NSUInteger)length error:(NSError **)error {
    // clang-format off
    return [self dataWithError:error source:^(polyglue::abi::Token *owner, polyglue::abi::ErrorDetails **details) { return polyglue_data_allocate(polyglue::detail::Runtime::context(), length, owner, details); }];
    // clang-format on
}

+ (instancetype)dataWithBytesOfData:(NSData *)data error:(NSError **)error {
    const BytesView view{static_cast<const uint8_t *>(data.bytes), data.length};
    // clang-format off
    return [self dataWithError:error source:^(polyglue::abi::Token *owner, polyglue::abi::ErrorDetails **details) { return polyglue_data_copy(polyglue::detail::Runtime::context(), view, owner, details); }];
    // clang-format on
}

+ (instancetype)dataWithError:(NSError **)error source:(NS_NOESCAPE PolyGlueDataSource)source {
    PolyGlueData *result = nil;
    // clang-format off
    Failures::run("", error, [&] {
        polyglue::abi::Token owner{};
        polyglue::detail::RuntimeCall runtime;
        runtime.require(source(&owner, runtime.details()));
        result = [[self alloc] initWithOwner:DataOwner(owner)];
    });
    // clang-format on
    return result;
}

+ (void)getCopies:(uint64_t *)copies bytes:(uint64_t *)bytes {
    polyglue_data_copy_count(copies, bytes);
}

- (instancetype)initWithOwner:(DataOwner &&)owner {
    self = [super init];

    if (self != nil) {
        storedOwner = std::move(owner);
    }

    return self;
}

- (polyglue::abi::Token)token {
    return storedOwner.token();
}

- (NSUInteger)length {
    uint64_t size = 0;
    return polyglue_data_size(storedOwner.token(), &size, nullptr) == polyglue::Status::Ok ? static_cast<NSUInteger>(size) : 0;
}

- (instancetype)sliceWithOffset:(NSUInteger)offset length:(NSUInteger)length error:(NSError **)error {
    // clang-format off
    return [PolyGlueData dataWithError:error source:^(polyglue::abi::Token *slice, polyglue::abi::ErrorDetails **details) { return polyglue_data_slice(self.token, offset, length, slice, details); }];
    // clang-format on
}

- (BOOL)readBytes:(void(NS_NOESCAPE ^)(const uint8_t *, NSUInteger))reader error:(NSError **)error {
    // clang-format off
    return Failures::run("", error, [&] { DataAccess<BytesView>::run(polyglue_data_read, storedOwner.token(), ^(BytesView view) { reader(view.data, static_cast<NSUInteger>(view.size)); }); });
    // clang-format on
}

- (BOOL)writeBytes:(void(NS_NOESCAPE ^)(uint8_t *, NSUInteger))writer error:(NSError **)error {
    // clang-format off
    return Failures::run("", error, [&] { DataAccess<MutableBytesView>::run(polyglue_data_write, storedOwner.token(), ^(MutableBytesView view) { writer(view.data, static_cast<NSUInteger>(view.size)); }); });
    // clang-format on
}

- (NSData *)bytesWithError:(NSError **)error {
    __block NSData *copy = nil;
    // clang-format off
    [self readBytes:^(const uint8_t *bytes, NSUInteger length) { copy = [NSData dataWithBytes:bytes length:length]; } error:error];
    // clang-format on
    return copy;
}

@end
