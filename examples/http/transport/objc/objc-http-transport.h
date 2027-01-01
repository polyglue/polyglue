@import TransportObjc;

NS_ASSUME_NONNULL_BEGIN

// The Objective-C HttpTransport. NSURLSession runs every request on its own nonblocking loop and calls the completion block once when the exchange ends.
@interface ObjcHttpTransport : NSObject <TptHttpTransport>
@end

NS_ASSUME_NONNULL_END
