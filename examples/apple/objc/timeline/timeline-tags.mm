#import "timeline-tags.h"

#import "records-private.h"

@implementation TimelineTags

// A tag past the declared cases must fail as an invalid descriptor for both an owning and a plain variant.
+ (BOOL)rejectsUnknownTags {
    polyglue_objc_timeline_variant_entry entry{};
    entry.tag = 99;
    polyglue_objc_timeline_variant_flag flag{};
    flag.tag = 3;
    int rejected = 0;

    try {
        (void)polyglue::ObjcConversion<polyglue_objc_timeline_variant_entry>::toObjc(entry);
    } catch (const polyglue::RuntimeError& failure) {
        rejected += failure.status() == polyglue::Status::InvalidDescriptor ? 1 : 0;
    }

    try {
        (void)polyglue::ObjcConversion<polyglue_objc_timeline_variant_flag>::toObjc(flag);
    } catch (const polyglue::RuntimeError& failure) {
        rejected += failure.status() == polyglue::Status::InvalidDescriptor ? 1 : 0;
    }

    return rejected == 2;
}

@end
