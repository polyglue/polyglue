#import "objc-catalog-lender.h"

@implementation ObjcCatalogLender

- (PolyGlueCatalogBookFaultResult *)lend:(NSString *)title error:(NSError **)error {
    if ([title isEqualToString:@"Broken"]) {
        *error = [NSError errorWithDomain:@"ObjcCatalogLender" code:1 userInfo:nil];
        return nil;
    }

    if ([title isEqualToString:@"Dune"]) {
        return [PolyGlueCatalogBookFaultResult successWithValue:[[PolyGlueCatalogBook alloc] initWithTitle:title shelf:PolyGlueCatalogShelfBack]];
    }

    return [PolyGlueCatalogBookFaultResult failureWithError:PolyGlueCatalogFaultLocked];
}

- (PolyGlueCatalogVoidFaultResult *)returnBook:(NSString *)title error:(NSError **)error {
    (void)error;
    return [title isEqualToString:@"Dune"] ? [PolyGlueCatalogVoidFaultResult success] : [PolyGlueCatalogVoidFaultResult failureWithError:PolyGlueCatalogFaultMissing];
}

@end
