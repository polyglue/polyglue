#pragma once

#include <polyglue/objc/attachment.hpp>
#include <polyglue/objc/convert.hpp>
#include <polyglue/objc/stream-pump.hpp>
#include <polyglue/objc/stream-source.hpp>
#include <polyglue/stream-abi.hpp>
#include <polyglue/stream-source.hpp>

namespace polyglue::objc {

template <typename T>
struct Convert<StreamSource<T>> : ConvertObject<Convert<StreamSource<T>>, PolyGlueStream *> {
    using Item = typename Convert<T>::Value;
    using Value = StreamSource<Item>;

    static Value read(id value, Limits &) {
        Values::require(value, [PolyGlueStream class]);
        return detail::StreamAbi::adopt<Item>([PolyGlueStreamPump pump:value items:TypedStreamItems<T>::items()]);
    }

    // The one source of a stream moves to its reader. It enters the attachment now, so reading it after Objective-C closed fails.
    static PolyGlueStream *write(Value value, Limits &) {
        PolyGlueStream *stream = [[PolyGlueStream alloc] initWithSource:detail::StreamAbi::release(value) items:TypedStreamItems<T>::items()];
        Attachment::hold([stream source]);
        return stream;
    }
};

}  // namespace polyglue::objc
