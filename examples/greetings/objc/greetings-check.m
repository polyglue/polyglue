#import <Foundation/Foundation.h>

#import "objc-greeter-relay.h"
#import "objc-greeting-listener.h"
#import "polyglue-objc.h"

// Objective-C calls the C++ factory on the class itself and passes its own listener as an ordinary argument.
int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        PolyGlueGreetingsGreeter *greeter = [PolyGlueGreetingsGreeter create:@"Hello" error:&error];

        if (greeter == nil) {
            return EXIT_FAILURE;
        }

        PolyGlueGreetingsGreeting *greeting = [greeter greet:@"Ana" error:&error];

        if (greeting == nil || ![greeting.text isEqualToString:@"Hello, Ana"]) {
            return EXIT_FAILURE;
        }

        ObjcGreetingListener *listener = [[ObjcGreetingListener alloc] init];
        int32_t count = 0;

        if (![greeter announce:listener name:@"Bia" result:&count error:&error] || count != 2 || ![listener.text isEqualToString:@"Hello, Bia"]) {
            return EXIT_FAILURE;
        }

        PolyGlueGreetingsGreeting *relayed = [greeter relay:[[ObjcGreeterRelay alloc] init] name:@"Caio" error:&error];

        if (relayed == nil || ![relayed.text isEqualToString:@"Relayed, Caio"] || relayed.count != 2) {
            return EXIT_FAILURE;
        }

        printf("Objective-C direct calls passed\n");
    }

    return EXIT_SUCCESS;
}
