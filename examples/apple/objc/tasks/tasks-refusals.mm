#import "tasks-refusals.h"

#import <polyglue/objc-cancellation-private.h>
#import <polyglue/objc-data-private.h>
#import <polyglue/objc-weak-ref-private.h>

#import "interfaces-private.h"

@implementation TasksRefusals

// Each conversion throws, so the entry that runs it answers with a status and never passes nil to an implementation.
+ (BOOL)refusesEndedReferences {
    const polyglue::abi::Token ended{};
    polyglue::abi::Token released{};
    released.ticket = UINT64_MAX;
    int refused = 0;

    // clang-format off
    const auto count = [&refused](auto convert) {
        try {
            (void)convert();
        } catch (const polyglue::RuntimeError& failure) {
            refused += failure.status() != polyglue::Status::Ok ? 1 : 0;
        }
    };

    count([&ended] { return polyglue::ObjcCallback<objc_tasks_step_table>::wrap(ended, false); });
    count([&ended] { return polyglue::ObjcCallback<objc_tasks_step_table>::wrap(ended, true); });
    count([&ended] { return polyglue::ObjcInterface<objc_tasks_taster_table>::retain(ended); });
    count([&ended] { return polyglue::ObjcData::retain(ended); });
    count([&ended] { return polyglue::ObjcCancellation::retain(ended); });
    count([&released] { return polyglue::ObjcWeak::retain(released, polyglue::ObjcWeak::opener<objc_tasks_taster_table>()); });
    // clang-format on
    return refused == 6;
}

@end
