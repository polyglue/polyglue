#include <stdio.h>
#include <stdlib.h>

@import Messages;

#include "values-interop.h"
#import "objc-store.h"

#define REQUIRE(condition) do { if (!(condition)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); abort(); } } while (0)

static void verifyCppProvider(polyglue_token context) {
    polyglue_token token = {0};
    REQUIRE(bind_cpp_value_store(context, &token) == POLYGLUE_OK);
    NSError *error = nil;
    PolyGlueObjcProvider *owner = [PolyGlueObjcProvider retainingNativeOwner:token error:&error];
    REQUIRE(owner != nil && polyglue_provider_release(token) == POLYGLUE_OK);
    id<PolyGlueMessagesStore> api = PolyGlueMessagesStoreConnect(owner, &error);
    REQUIRE(api != nil && [owner closeWithError:&error]);

    const unichar characters[] = {0xfeff, 'e', 0x0301, 0, 0xd83d, 0xdca1};
    NSString *text = [NSString stringWithCharacters:characters length:6];
    NSMutableString *mutableText = [text mutableCopy];
    PolyGlueMessagesHeader *header = [[PolyGlueMessagesHeader alloc] initWithText:mutableText active:YES];
    [mutableText setString:@"changed"];
    REQUIRE([header.text isEqualToString:text]);

    uint8_t buffer[32] = {0xff, 0, 0x80};
    NSData *expected = [NSData dataWithBytes:buffer length:sizeof(buffer)];
    NSData *input = [NSData dataWithBytesNoCopy:buffer length:sizeof(buffer) freeWhenDone:NO];
    PolyGlueMessagesPacket *packet = [[PolyGlueMessagesPacket alloc] initWithPayload:input header:header];
    buffer[0] = 0;
    REQUIRE([packet.payload isEqualToData:expected]);

    PolyGlueMessagesPacket *value = [api echo:packet error:&error];
    REQUIRE([value isEqual:packet] && value.hash == packet.hash);
    REQUIRE([value.header.text isEqualToString:text] && [value.payload isEqualToData:expected]);
    REQUIRE([[api text:text error:&error] isEqualToString:text]);
    REQUIRE([[api binary:expected error:&error] isEqualToData:expected]);
    REQUIRE([[api text:@"" error:&error] isEqualToString:@""]);
    REQUIRE([[api binary:[NSData data] error:&error] isEqualToData:[NSData data]]);
    uint64_t length = 0;
    REQUIRE([api length:text result:&length error:&error] && length == 11);
    REQUIRE([api text:@"bad result" error:&error] == nil && error.code == PolyGlueStatusInvalidDescriptor);

    const unichar surrogate = 0xd800;
    NSString *invalid = [NSString stringWithCharacters:&surrogate length:1];
    REQUIRE([api text:invalid error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);

    PolyGlueMessagesHeader *composed = [[PolyGlueMessagesHeader alloc] initWithText:@"é" active:YES];
    PolyGlueMessagesHeader *decomposed = [[PolyGlueMessagesHeader alloc] initWithText:@"é" active:YES];
    REQUIRE(![composed isEqual:decomposed]);
}

static void verifyObjcProvider(polyglue_token context) {
    NSError *error = nil;
    PolyGlueObjcProvider *owner = PolyGlueMessagesStoreBind([[ObjcStore alloc] init], context, &error);
    REQUIRE(owner != nil);
    polyglue_token token = {0};
    REQUIRE([owner retainNativeOwner:&token error:&error]);
    REQUIRE(verify_foreign_value_store(token) == POLYGLUE_OK && polyglue_provider_release(token) == POLYGLUE_OK);

    id<PolyGlueMessagesStore> api = PolyGlueMessagesStoreConnect(owner, &error);
    REQUIRE(api != nil && [owner closeWithError:&error]);
    REQUIRE([api text:@"invalid Objective-C result" error:&error] == nil && error.code == PolyGlueStatusInvalidDescriptor);
}

int main(void) {
    @autoreleasepool {
        polyglue_token context = {0};
        REQUIRE(polyglue_context_open(&context) == POLYGLUE_OK);
        @autoreleasepool {
            verifyCppProvider(context);
            verifyObjcProvider(context);
        }
        REQUIRE(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
        puts("Objective-C text and bytes interop passed");
    }
}
