#import "timeline-tags.h"

#import "records-private.h"

@implementation TimelineTags

// A tag past the declared cases must fail as an invalid descriptor for both an owning and a plain variant.
+ (BOOL)rejectsUnknownTags {
    objc_timeline_entry entry{};
    entry.tag = 99;
    objc_timeline_flag flag{};
    flag.tag = 3;
    int rejected = 0;

    try {
        (void)polyglue::ObjcConversion<objc_timeline_entry>::toObjc(entry);
    } catch (const polyglue::RuntimeError& failure) {
        rejected += failure.status() == polyglue::Status::InvalidDescriptor ? 1 : 0;
    }

    try {
        (void)polyglue::ObjcConversion<objc_timeline_flag>::toObjc(flag);
    } catch (const polyglue::RuntimeError& failure) {
        rejected += failure.status() == polyglue::Status::InvalidDescriptor ? 1 : 0;
    }

    return rejected == 2;
}

@end
