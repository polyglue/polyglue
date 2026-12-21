#import <Foundation/Foundation.h>

// The benchmark also includes the C++ bindings, whose C header vault.h differs from the Objective-C umbrella header Vault.h only in case, so it imports the Objective-C declarations by their own headers.
#import "vault-entry.h"
#import "vault-vault.h"

#include <time.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <vector>

#include "cpp-vault.hpp"
#include "fault-injector.hpp"

using vault::sample::FaultInjector;

// Records the latency of calls from Objective-C into the C++ vault through the generated Objective-C++ glue, and of a C++ call back into an Objective-C block, as evidence without a threshold.
@interface VaultBench : NSObject
@end

@implementation VaultBench

static const int warmup = 2000;
static const int samples = 5000;

// Times one call at a time, so the median and tails describe a single crossing of the generated glue, and counts the C++ allocations of the process per call.
+ (NSDictionary *)measure:(NSString *)name call:(void (^)(void))call {
    for (int index = 0; index < warmup; ++index) {
        @autoreleasepool {
            call();
        }
    }

    std::vector<uint64_t> durations(samples);
    const auto allocationsBefore = FaultInjector::total.load();

    for (int index = 0; index < samples; ++index) {
        @autoreleasepool {
            const auto start = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
            call();
            durations[index] = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - start;
        }
    }

    const double allocations = static_cast<double>(FaultInjector::total.load() - allocationsBefore) / samples;
    std::sort(durations.begin(), durations.end());
    const auto median = durations[samples / 2];
    const auto p95 = durations[samples * 95 / 100];
    const auto p99 = durations[samples * 99 / 100];
    std::printf("%-36s median %8llu  p95 %8llu  p99 %8llu  allocations %.2f\n", name.UTF8String, median, p95, p99, allocations);
    return @{@"name" : name, @"median" : @(median), @"p95" : @(p95), @"p99" : @(p99), @"allocations" : @(allocations)};
}

+ (int)run:(NSString *)outputPath {
    polyglue::ServiceRegistry::set<vault::Vault>(std::make_shared<vault::sample::CppVault>("main"));
    NSMutableArray *cases = [NSMutableArray array];

    @autoreleasepool {
        VaultVault *vault = [VaultVaultService getWithError:nil];
        const uint8_t receipt[] = {0, 255, 128};
        VaultEntry *entry = [[VaultEntry alloc] initWithLabel:@"rent" cents:1200 kind:VaultKindWithdrawal receipt:[NSData dataWithBytes:receipt length:sizeof(receipt)] tags:@[ @"home", @"monthly" ] memo:@"paid"];
        VaultAudit audit = ^NSString *(VaultEntry *audited, NSError **) {
          return audited.label;
        };
        [cases addObject:[VaultBench measure:@"call with a scalar result"
                                        call:^{
                                          [vault withdraw:40 error:nil];
                                        }]];
        [cases addObject:[VaultBench measure:@"call with text and a list of text"
                                        call:^{
                                          [vault labels:@"home " error:nil];
                                        }]];
        [cases addObject:[VaultBench measure:@"call with a record"
                                        call:^{
                                          [vault store:entry error:nil];
                                        }]];
        [cases addObject:[VaultBench measure:@"call back into Objective-C"
                                        call:^{
                                          [vault review:audit error:nil];
                                        }]];
        [cases addObject:[VaultBench measure:@"service slot lookup and call"
                                        call:^{
                                          [[VaultVaultService getWithError:nil] withdraw:40 error:nil];
                                        }]];
        [cases addObject:[VaultBench measure:@"take and release an interface reference"
                                        call:^{
                                          // The inner pool ends inside the timed call, so the release of the branch is measured too.
                                          @autoreleasepool {
                                              [vault branch:@"north" error:nil];
                                          }
                                        }]];
    }

    polyglue::ServiceRegistry::clear<vault::Vault>();
    NSDictionary *report = @{@"build" : @"release", @"host" : @"objective-c", @"runtime" : [NSProcessInfo processInfo].operatingSystemVersionString, @"platform" : @"macOS", @"samples" : @(samples), @"warmup" : @(warmup), @"unit" : @"ns per operation", @"cases" : cases};
    NSData *data = [NSJSONSerialization dataWithJSONObject:report options:NSJSONWritingSortedKeys error:nil];

    if (data == nil || ![data writeToFile:outputPath atomically:YES]) {
        std::fprintf(stderr, "The benchmark could not write %s\n", outputPath.UTF8String);
        return EXIT_FAILURE;
    }

    std::printf("Generated Objective-C glue benchmark recorded %lu cases\n", (unsigned long)cases.count);
    return EXIT_SUCCESS;
}

@end

int main(int argc, const char *argv[]) {
    if (argc != 2) {
        std::fprintf(stderr, "The benchmark needs an output path\n");
        return EXIT_FAILURE;
    }

    return [VaultBench run:@(argv[1])];
}
