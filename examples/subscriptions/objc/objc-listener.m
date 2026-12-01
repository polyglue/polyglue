#import "objc-listener.h"

@implementation ObjcListener {
    NSMutableArray<NSString *> *storedTopics;
}

- (instancetype)init {
    self = [super init];

    if (self != nil) {
        storedTopics = [[NSMutableArray alloc] init];
    }

    return self;
}

- (NSArray<NSString *> *)topics {
    return [storedTopics copy];
}

- (BOOL)heard:(NSString *)topic error:(NSError **)error {
    (void)error;
    [storedTopics addObject:topic];
    return YES;
}

@end
