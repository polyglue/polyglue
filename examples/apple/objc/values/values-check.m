#import <polyglue/objc/error.h>
#import <polyglue/objc/service-registry.h>
#include <stdio.h>
#include <stdlib.h>

@import Messages;

#include "values-interop.h"
#import "objc-store.h"

#define REQUIRE(condition) do { if (!(condition)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); abort(); } } while (0)

static void verifyCppProvider(void) {
    REQUIRE(set_cpp_value_store_service() == POLYGLUE_OK);
    NSError *error = nil;
    id<MessagesStore> api = [PolyGlueServiceRegistry get:@protocol(MessagesStore) error:&error];
    REQUIRE(api != nil && error == nil);

    const unichar characters[] = {0xfeff, 'e', 0x0301, 0, 0xd83d, 0xdca1};
    NSString *text = [NSString stringWithCharacters:characters length:6];
    NSMutableString *mutableText = [text mutableCopy];
    MessagesEnvelope *envelope = [[MessagesEnvelope alloc] initWithText:mutableText active:YES];
    [mutableText setString:@"changed"];
    REQUIRE([envelope.text isEqualToString:text]);

    uint8_t buffer[32] = {0xff, 0, 0x80};
    NSData *expected = [NSData dataWithBytes:buffer length:sizeof(buffer)];
    NSData *input = [NSData dataWithBytesNoCopy:buffer length:sizeof(buffer) freeWhenDone:NO];
    MessagesLetter *letter = [[MessagesLetter alloc] initWithPayload:input envelope:envelope];
    buffer[0] = 0;
    REQUIRE([letter.payload isEqualToData:expected]);

    MessagesLetter *value = [api echo:letter error:&error];
    REQUIRE([value isEqual:letter] && value.hash == letter.hash);
    REQUIRE([value.envelope.text isEqualToString:text] && [value.payload isEqualToData:expected]);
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

    MessagesEnvelope *composed = [[MessagesEnvelope alloc] initWithText:@"é" active:YES];
    MessagesEnvelope *decomposed = [[MessagesEnvelope alloc] initWithText:@"é" active:YES];
    REQUIRE(![composed isEqual:decomposed]);
}

static void verifyObjcProvider(void) {
    NSError *error = nil;
    REQUIRE([PolyGlueServiceRegistry set:@protocol(MessagesStore) object:[[ObjcStore alloc] init] error:&error]);
    REQUIRE(verify_value_store_service() == POLYGLUE_OK);

    id<MessagesStore> api = [PolyGlueServiceRegistry get:@protocol(MessagesStore) error:&error];
    REQUIRE(api != nil && error == nil);
    REQUIRE([api text:@"invalid Objective-C result" error:&error] == nil && error.code == PolyGlueStatusInvalidDescriptor);
    REQUIRE([PolyGlueServiceRegistry clear:@protocol(MessagesStore) error:&error]);
}

int main(void) {
    @autoreleasepool {
        @autoreleasepool {
            verifyCppProvider();
            verifyObjcProvider();
        }
        puts("Objective-C text and bytes interop passed");
    }
}
