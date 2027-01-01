#import <polyglue/objc/error.h>
#import "greetings-greeter.h"
#import "greetings-greeting.h"
#import <Foundation/Foundation.h>

#import "objc-greeter-relay.h"
#import "objc-greeting-listener.h"
#import "objc-refusing-listener.h"

// Objective-C calls the C++ factory on the class itself and passes its own listener as an ordinary argument.
int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        GreetingsGreeter *greeter = [GreetingsGreeter create:@"Hello" error:&error];

        if (greeter == nil) {
            return EXIT_FAILURE;
        }

        GreetingsGreeting *greeting = [greeter greet:@"Ana" error:&error];

        if (greeting == nil || ![greeting.text isEqualToString:@"Hello, Ana"]) {
            return EXIT_FAILURE;
        }

        ObjcGreetingListener *listener = [[ObjcGreetingListener alloc] init];
        int32_t count = 0;

        if (![greeter announce:listener name:@"Bia" result:&count error:&error] || count != 2 || ![listener.text isEqualToString:@"Hello, Bia"]) {
            return EXIT_FAILURE;
        }

        GreetingsGreeting *relayed = [greeter relay:[[ObjcGreeterRelay alloc] init] name:@"Caio" error:&error];

        if (relayed == nil || ![relayed.text isEqualToString:@"Relayed, Caio"] || relayed.count != 2) {
            return EXIT_FAILURE;
        }

        // A C++ failure reaches Objective-C with the operation and safe message it published.
        error = nil;

        if ([greeter greet:@"" error:&error] != nil || error.code != PolyGlueStatusProviderFailed || ![error.localizedDescription isEqualToString:@"A greeting needs a name"] || ![error.userInfo[PolyGlueErrorOperationKey] isEqualToString:@"greetings.Greeter.greet"]) {
            return EXIT_FAILURE;
        }

        // An Objective-C listener's error crosses into C++ and comes back with the listener's operation and message.
        error = nil;

        if ([greeter announce:[[ObjcRefusingListener alloc] init] name:@"Gil" result:&count error:&error] || error.code != PolyGlueStatusProviderFailed || ![error.localizedDescription isEqualToString:@"The listener refused"] || ![error.userInfo[PolyGlueErrorOperationKey] isEqualToString:@"greetings.GreetingListener.onGreeting"]) {
            return EXIT_FAILURE;
        }

        printf("Objective-C direct calls passed\n");
    }

    return EXIT_SUCCESS;
}
