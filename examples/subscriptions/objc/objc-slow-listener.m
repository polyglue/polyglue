#import "objc-slow-listener.h"

#import "subscriptions-level-exchange.h"

@interface ObjcSlowListener ()
@property(atomic) NSArray<NSNumber *> *levels;
@property(atomic) BOOL overlapped;
@property(atomic) BOOL busy;
@property(nonatomic, readonly) BOOL refuses;
@end

@implementation ObjcSlowListener

- (instancetype)initWithRefuses:(BOOL)refuses {
    self = [super init];

    if (self != nil) {
        _levels = @[];
        _refuses = refuses;
    }

    return self;
}

- (void)receive:(int32_t)level completion:(void (^)(NSError *_Nullable error))completion {
    self.overlapped = self.overlapped || self.busy;
    self.busy = YES;

    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_MSEC), dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
      self.levels = [self.levels arrayByAddingObject:@(level)];
      self.busy = NO;
      completion(self.refuses ? [NSError errorWithDomain:@"ObjcSlowListener" code:1 userInfo:@{NSLocalizedDescriptionKey : @"The listener is full"}] : nil);
    });
}

@end
