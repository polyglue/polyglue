#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C auditor that C++ calls with a dictionary and a set it built.
@interface ObjcLedgerAuditor : NSObject <PolyGlueLedgerAuditor>
@end

NS_ASSUME_NONNULL_END
