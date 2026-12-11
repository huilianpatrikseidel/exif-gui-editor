#include "net/HttpClient.h"

#if defined(__APPLE__)
#import <Foundation/Foundation.h>

namespace ege {

HttpResponse httpGet(const std::string& url, const std::string& userAgent, int timeoutMs) {
    HttpResponse resp;
    @autoreleasepool {
        NSString* nsUrlStr = [NSString stringWithUTF8String:url.c_str()];
        NSURL* nsUrl = [NSURL URLWithString:nsUrlStr];
        if (!nsUrl) {
            resp.error = "Invalid URL";
            return resp;
        }
        NSMutableURLRequest* req = [NSMutableURLRequest requestWithURL:nsUrl];
        req.timeoutInterval = static_cast<NSTimeInterval>(timeoutMs) / 1000.0;
        [req setValue:[NSString stringWithUTF8String:userAgent.c_str()]
   forHTTPHeaderField:@"User-Agent"];

        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        __block NSData* data = nil;
        __block NSURLResponse* urlResp = nil;
        __block NSError* err = nil;

        NSURLSessionDataTask* task =
            [[NSURLSession sharedSession] dataTaskWithRequest:req
                                            completionHandler:^(NSData* d, NSURLResponse* r, NSError* e) {
                                                data = d;
                                                urlResp = r;
                                                err = e;
                                                dispatch_semaphore_signal(sem);
                                            }];
        [task resume];
        dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);

        if (err) {
            resp.error = [[err localizedDescription] UTF8String];
            return resp;
        }
        if ([urlResp isKindOfClass:[NSHTTPURLResponse class]]) {
            resp.statusCode = static_cast<int>([(NSHTTPURLResponse*)urlResp statusCode]);
        }
        if (data && [data length] > 0) {
            const auto* bytes = static_cast<const uint8_t*>([data bytes]);
            resp.body.assign(bytes, bytes + [data length]);
        }
    }
    return resp;
}

}  // namespace ege
#endif
