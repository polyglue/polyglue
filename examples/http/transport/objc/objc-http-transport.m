#import "objc-http-transport.h"

@implementation ObjcHttpTransport {
    NSURLSession *session;
}

- (instancetype)init {
    self = [super init];

    if (self != nil) {
        NSURLSessionConfiguration *configuration = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        configuration.timeoutIntervalForRequest = 5;
        session = [NSURLSession sessionWithConfiguration:configuration];
    }

    return self;
}

- (void)fetch:(TptHttpRequest *)input body:(NSData *)body completion:(void (^)(TptHttpReply *result, NSError *error))completion {
    NSURL *url = [NSURL URLWithString:input.url];

    if (url == nil) {
        completion(nil, [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorBadURL userInfo:nil]);
        return;
    }

    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:url];
    request.HTTPMethod = input.method;
    request.HTTPBody = body;

    for (TptHttpHeader *field in input.headers) {
        [request addValue:field.value forHTTPHeaderField:field.name];
    }

    NSURLSessionDataTask *task = [session dataTaskWithRequest:request completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
        if (error != nil) {
            completion(nil, error);
            return;
        }

        if (![response isKindOfClass:[NSHTTPURLResponse class]]) {
            completion(nil, [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorBadServerResponse userInfo:nil]);
            return;
        }

        NSHTTPURLResponse *reply = (NSHTTPURLResponse *)response;
        NSMutableArray<TptHttpHeader *> *headers = [NSMutableArray array];

        [reply.allHeaderFields enumerateKeysAndObjectsUsingBlock:^(id name, id value, BOOL *stop) {
            (void)stop;

            if ([name isKindOfClass:[NSString class]] && [value isKindOfClass:[NSString class]]) {
                [headers addObject:[[TptHttpHeader alloc] initWithName:name value:value]];
            }
        }];

        completion([[TptHttpReply alloc] initWithStatus:(int32_t)reply.statusCode headers:headers body:data ?: [NSData data]], nil);
    }];
    [task resume];
}

@end
