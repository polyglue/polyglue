#pragma once

#import <Foundation/Foundation.h>

// The deliver block of a producer, of which only the first call counts. A producer that lets it go without a call fails the read.
@interface PolyGlueStreamDelivery : NSObject
- (instancetype)initWithReceiver:(void (^)(id item, NSError* error))receiver;
- (void)deliver:(id)item error:(NSError*)error;
@end
