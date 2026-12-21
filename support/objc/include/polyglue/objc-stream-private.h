#pragma once

#import <polyglue/objc-stream.h>
#include <polyglue/stream.h>

NS_ASSUME_NONNULL_BEGIN

namespace polyglue {

// Takes one event of a subscription. It returns false while no event is ready, and otherwise sets the item, or leaves it nil and sets the status that ended the stream with the details of a failed end, which the caller then owns.
using ObjcStreamTake = bool (*)(abi::Token subscription, __strong id _Nullable *_Nonnull item, Status *_Nonnull status, abi::ErrorDetails *_Nullable *_Nonnull details);

// Offers one Objective-C item to a native stream, with the status of the offer.
using ObjcStreamOffer = Status (*)(abi::Token producer, id item);

// Each generated stream reads its typed events through the specialization for its event type.
template <typename Event>
struct ObjcStreamReader;

// Each generated stream that Objective-C produces converts its items through the specialization for its event type.
template <typename Event>
struct ObjcStreamWriter;

}  // namespace polyglue

@interface PolyGlueObjcStream ()
- (instancetype)initTakingSource:(polyglue::abi::Token)source take:(polyglue::ObjcStreamTake)take;
@end

NS_ASSUME_NONNULL_END
