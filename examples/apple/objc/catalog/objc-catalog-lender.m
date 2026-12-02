#import "objc-catalog-lender.h"

@implementation ObjcCatalogLender

- (CatalogBookFaultResult *)lend:(NSString *)title error:(NSError **)error {
    if ([title isEqualToString:@"Broken"]) {
        *error = [NSError errorWithDomain:@"ObjcCatalogLender" code:1 userInfo:nil];
        return nil;
    }

    if ([title isEqualToString:@"Dune"]) {
        return [CatalogBookFaultResult successWithValue:[[CatalogBook alloc] initWithTitle:title shelf:CatalogShelfBack]];
    }

    return [CatalogBookFaultResult failureWithError:CatalogFaultLocked];
}

- (CatalogVoidFaultResult *)returnBook:(NSString *)title error:(NSError **)error {
    (void)error;
    return [title isEqualToString:@"Dune"] ? [CatalogVoidFaultResult success] : [CatalogVoidFaultResult failureWithError:CatalogFaultMissing];
}

@end
