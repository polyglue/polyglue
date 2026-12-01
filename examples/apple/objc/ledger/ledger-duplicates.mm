#import "ledger-duplicates.h"

#import "records-private.h"

@implementation LedgerDuplicates

// A set or dictionary that repeats a key must fail as an invalid descriptor, never collapse to one entry.
+ (BOOL)rejectsDuplicateKeys {
    const uint64_t numbers[] = {7, 7};
    polyglue_objc_ledger_set_uint64 set{numbers, 2};
    const polyglue_objc_ledger_map_6_string_int64_entry entries[] = {{{reinterpret_cast<const uint8_t *>("a"), 1}, 1}, {{reinterpret_cast<const uint8_t *>("a"), 1}, 2}};
    polyglue_objc_ledger_map_6_string_int64 map{entries, 2};
    int rejected = 0;

    try {
        (void)polyglue::ObjcConversion<polyglue_objc_ledger_set_uint64>::toObjc(set);
    } catch (const polyglue::RuntimeError& failure) {
        rejected += failure.status() == polyglue::Status::InvalidDescriptor ? 1 : 0;
    }

    try {
        (void)polyglue::ObjcConversion<polyglue_objc_ledger_map_6_string_int64>::toObjc(map);
    } catch (const polyglue::RuntimeError& failure) {
        rejected += failure.status() == polyglue::Status::InvalidDescriptor ? 1 : 0;
    }

    return rejected == 2;
}

// A tier that the IDL never declared must fail as an invalid descriptor when it comes from native code.
+ (BOOL)rejectsUndeclaredTiers {
    const polyglue_objc_ledger_enum_tier tiers[] = {0, 9};
    polyglue_objc_ledger_set_enum_tier set{tiers, 2};

    try {
        (void)polyglue::ObjcConversion<polyglue_objc_ledger_set_enum_tier>::toObjc(set);
    } catch (const polyglue::RuntimeError& failure) {
        return failure.status() == polyglue::Status::InvalidDescriptor;
    }

    return NO;
}

@end
