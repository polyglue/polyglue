#import "objc-catalog-reader.h"

#import "catalog-book.h"

@implementation ObjcCatalogReader {
    int32_t storedWeight;
}

- (instancetype)initWithWeight:(int32_t)weight {
    self = [super init];

    if (self != nil) {
        storedWeight = weight;
    }

    return self;
}

- (BOOL)read:(CatalogBook *)book result:(int32_t *)result error:(NSError **)error {
    (void)error;
    *result = storedWeight * (int32_t)[book.title lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
    return YES;
}

@end
