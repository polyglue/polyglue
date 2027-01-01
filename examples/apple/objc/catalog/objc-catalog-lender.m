#import "objc-catalog-lender.h"

#import <polyglue/objc/result.h>
#import "catalog-book.h"
#import "catalog-fault.h"
#import "catalog-shelf.h"

@implementation ObjcCatalogLender

- (PolyGlueResult *)lend:(NSString *)title error:(NSError **)error {
    if ([title isEqualToString:@"Broken"]) {
        *error = [NSError errorWithDomain:@"ObjcCatalogLender" code:1 userInfo:nil];
        return nil;
    }

    if ([title isEqualToString:@"Dune"]) {
        return [PolyGlueResult success:[[CatalogBook alloc] initWithTitle:title shelf:CatalogShelfBack]];
    }

    return [PolyGlueResult failure:@(CatalogFaultLocked)];
}

- (PolyGlueResult *)returnBook:(NSString *)title error:(NSError **)error {
    (void)error;
    return [title isEqualToString:@"Dune"] ? [PolyGlueResult success:nil] : [PolyGlueResult failure:@(CatalogFaultMissing)];
}

@end
