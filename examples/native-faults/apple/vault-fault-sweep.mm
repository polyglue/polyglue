#import <Foundation/Foundation.h>

// The sweep also includes the C++ bindings, whose C header vault.h differs from the Objective-C umbrella header Vault.h only in case, so it imports the Objective-C declarations by their own headers.
#import "vault-entry.h"
#import "vault-vault.h"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <polyglue/service-registry.hpp>

#include "cpp-vault.hpp"
#include "fault-injector.hpp"

using vault::sample::FaultInjector;

typedef BOOL (^VaultScenario)(VaultVault *vault, NSError **error);

// Fails every C++ allocation of the process in turn, from the Objective-C proxy through the generated Objective-C++ glue into the C++ vault and back into an Objective-C block. Each call must either return the exact result or report a typed NSError, and must leave no allocation behind once its autorelease pool drains.
@interface VaultFaultSweep : NSObject
@end

@implementation VaultFaultSweep

static const char *currentScenario = "";
static long currentPoint = -1;

+ (void)expect:(BOOL)condition what:(const char *)what {
    if (!condition) {
        std::fprintf(stderr, "%s: allocation point %ld failed the check: %s\n", currentScenario, currentPoint, what);
        std::abort();
    }
}

// The object the audit block captures, so the sweep can prove the glue releases the block it retained once the call and its autorelease pool end.
static __weak NSObject *auditSentinel = nil;
static VaultEntry *rent = nil;
static VaultEntry *food = nil;

// A record initializer copies its lists like any Foundation collection, which raises NSMallocException when memory runs out, so the sweep builds its arguments before it arms a failure.
+ (void)prepare {
    const uint8_t receipt[] = {0, 255, 128};
    rent = [[VaultEntry alloc] initWithLabel:@"rent" cents:1200 kind:VaultKindWithdrawal receipt:[NSData dataWithBytes:receipt length:sizeof(receipt)] tags:@[ @"home", @"monthly" ] memo:@"\u00e9 paid"];
    food = [[VaultEntry alloc] initWithLabel:@"food" cents:300 kind:VaultKindWithdrawal receipt:[NSData data] tags:@[] memo:nil];
}

+ (NSArray<NSArray *> *)scenarios {
    // clang-format off
    return @[
        @[ @"store a record", ^BOOL(VaultVault *vault, NSError **error) {
            VaultEntry *stored = [vault store:rent error:error];

            if (stored == nil) {
                return NO;
            }

            const uint8_t receipt[] = {0, 255, 128};
            [VaultFaultSweep expect:[stored.label isEqualToString:@"main: rent"] what:"the stored label"];
            [VaultFaultSweep expect:[stored.receipt isEqualToData:[NSData dataWithBytes:receipt length:sizeof(receipt)]] what:"the stored receipt"];
            [VaultFaultSweep expect:[stored.tags isEqualToArray:(@[ @"home", @"monthly", @"kept" ])] what:"the stored tags"];
            [VaultFaultSweep expect:[stored.memo isEqualToString:@"\u00e9 paid"] what:"the stored memo"];
            return YES;
        } ],
        @[ @"list labels", ^BOOL(VaultVault *vault, NSError **error) {
            NSArray<NSString *> *labels = [vault labels:@"home " error:error];

            if (labels == nil) {
                return NO;
            }

            [VaultFaultSweep expect:[labels isEqualToArray:(@[ @"home rent", @"home food" ])] what:"the labels"];
            return YES;
        } ],
        @[ @"sum a list of records", ^BOOL(VaultVault *vault, NSError **error) {
            NSDictionary<NSString *, NSNumber *> *sums = [vault totals:@[ rent, rent, food ] error:error];

            if (sums == nil) {
                return NO;
            }

            [VaultFaultSweep expect:[sums isEqualToDictionary:(@{@"rent" : @2400, @"food" : @300})] what:"the totals"];
            return YES;
        } ],
        @[ @"find an optional record", ^BOOL(VaultVault *vault, NSError **error) {
            VaultEntry *found = nil;
            VaultEntry *missing = nil;

            if (![vault find:@"rent" result:&found error:error] || ![vault find:nil result:&missing error:error]) {
                return NO;
            }

            [VaultFaultSweep expect:found != nil && [found.memo isEqualToString:@"monthly"] what:"the found entry"];
            [VaultFaultSweep expect:missing == nil what:"the missing entry"];
            return YES;
        } ],
        @[ @"return a business result", ^BOOL(VaultVault *vault, NSError **error) {
            VaultInt64RefusalResult *allowed = [vault withdraw:40 error:error];

            if (allowed == nil) {
                return NO;
            }

            VaultInt64RefusalResult *refused = [vault withdraw:400 error:error];

            if (refused == nil) {
                return NO;
            }

            [VaultFaultSweep expect:allowed.isSuccess && allowed.value == 60 what:"the allowed withdrawal"];
            [VaultFaultSweep expect:!refused.isSuccess && refused.error == VaultRefusalOverdrawn what:"the refused withdrawal"];
            return YES;
        } ],
        @[ @"call back the caller", ^BOOL(VaultVault *vault, NSError **error) {
            NSObject *sentinel = [[NSObject alloc] init];
            auditSentinel = sentinel;
            NSString *audited = [vault review:^NSString *(VaultEntry *entry, NSError **) { return [NSString stringWithFormat:@"audited %@ %lu %@", entry.label, (unsigned long)entry.tags.count, sentinel.class]; } error:error];

            if (audited == nil) {
                return NO;
            }

            [VaultFaultSweep expect:[audited isEqualToString:@"audited coffee 2 NSObject"] what:"the audit line"];
            return YES;
        } ],
        @[ @"return an interface", ^BOOL(VaultVault *vault, NSError **error) {
            VaultVault *branch = [vault branch:@"north" error:error];

            if (branch == nil) {
                return NO;
            }

            NSArray<NSString *> *labels = [branch labels:@"" error:error];

            if (labels == nil) {
                return NO;
            }

            VaultEntry *stored = [branch store:rent error:error];

            if (stored == nil) {
                return NO;
            }

            [VaultFaultSweep expect:[labels isEqualToArray:(@[ @"rent", @"food" ])] what:"the branch labels"];
            [VaultFaultSweep expect:[stored.label isEqualToString:@"main/north: rent"] what:"the branch label"];
            return YES;
        } ],
    ];
    // clang-format on
}

+ (BOOL)call:(VaultScenario)scenario vault:(VaultVault *)vault {
    NSError *error = nil;
    BOOL completed = NO;

    @autoreleasepool {
        try {
            completed = scenario(vault, &error);
        } catch (const std::bad_alloc &) {
            [VaultFaultSweep expect:NO what:"no allocation failure escapes the generated glue"];
        }

        if (!completed) {
            [VaultFaultSweep expect:[error.domain isEqualToString:PolyGlueObjcErrorDomain] what:"the error domain"];
            [VaultFaultSweep expect:error.code == PolyGlueStatusResourceExhausted || error.code == PolyGlueStatusProviderFailed what:"the error status"];
        }

        error = nil;
    }

    [VaultFaultSweep expect:auditSentinel == nil what:"the block the glue retained is released"];
    return completed;
}

+ (long)sweep:(VaultScenario)scenario vault:(VaultVault *)vault {
    // A first call creates what the runtime keeps for the process, so the sweep starts from a settled baseline.
    currentPoint = -1;
    [VaultFaultSweep expect:[VaultFaultSweep call:scenario vault:vault] what:"the call without an injected failure"];

    for (long point = 0;; ++point) {
        currentPoint = point;
        const auto baseline = FaultInjector::live.load();
        FaultInjector::arm(point);
        const auto completed = [VaultFaultSweep call:scenario vault:vault];
        const auto fired = FaultInjector::disarm();

        if (FaultInjector::live.load() != baseline) {
            std::fprintf(stderr, "%s: allocation point %ld left %ld live allocations\n", currentScenario, point, FaultInjector::live.load() - baseline);
        }

        [VaultFaultSweep expect:FaultInjector::live.load() == baseline what:"the live allocations"];

        if (!fired) {
            [VaultFaultSweep expect:completed what:"the call without an injected failure"];
            return point;
        }
    }
}

+ (int)run {
    [VaultFaultSweep prepare];
    polyglue::ServiceRegistry::set<vault::Vault>(std::make_shared<vault::sample::CppVault>("main"));
    long points = 0;
    NSArray<NSArray *> *all = [VaultFaultSweep scenarios];

    @autoreleasepool {
        VaultVault *vault = [VaultVaultService getWithError:nil];
        [VaultFaultSweep expect:vault != nil what:"the vault service"];

        for (NSArray *scenario in all) {
            NSString *name = scenario[0];
            currentScenario = name.UTF8String;
            const auto reached = [VaultFaultSweep sweep:scenario[1] vault:vault];
            [VaultFaultSweep expect:reached > 0 what:"an allocation point"];
            std::printf("%-26s %ld allocation points\n", currentScenario, reached);
            points += reached;
        }
    }

    polyglue::ServiceRegistry::clear<vault::Vault>();
    std::printf("Generated Objective-C glue fault sweep passed: %lu calls, %ld injected failures\n", (unsigned long)all.count, points);
    return EXIT_SUCCESS;
}

@end

int main() {
    return [VaultFaultSweep run];
}
