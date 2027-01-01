#ifndef POLYGLUE_PYTHON_STREAM_READER_HPP
#define POLYGLUE_PYTHON_STREAM_READER_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <memory>
#include <polyglue/error-details-abi.hpp>
#include <polyglue/python/attachment.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/signal.hpp>
#include <polyglue/python/unlocked.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <polyglue/stream-abi.hpp>

namespace polyglue::python {

// The reading end of a stream in Python. It asks for one item at a time, and a reader that closed or saw the end stays at the end.
class StreamReader {
   public:
    using Item = Ref (*)(void* item);

    // Takes the one source of a stream.
    StreamReader(abi::Token source, Item item) : storedSource(source), storedSubscription(subscribe(source)), storedItem(item) { Attachment::hold(storedSubscription.token()); }

    void watch(PyObject* signal) {
        if (storedEnded) {
            Signal(signal).notify();
            return;
        }

        if (!storedAsked) {
            detail::RuntimeCall runtime;
            runtime.require(Unlocked::call(polyglue_stream_request, storedSubscription.token(), 1, runtime.details()));
            storedAsked = true;
        }

        Signal::watch(signal, storedSubscription.token(), polyglue_stream_watch);
    }

    // The next item, or the exception that ends an async loop.
    Ref next() {
        if (!storedEnded) {
            abi::StreamEvent event{};
            detail::RuntimeCall runtime;
            runtime.require(polyglue_stream_pull(storedSubscription.token(), &event, runtime.details()));
            const std::unique_ptr<void, abi::Destroy> payload(event.item.data, event.item.destroy);
            storedAsked = false;

            if (event.kind == abi::streamItem) {
                return storedItem(event.item.data);
            }

            storedEnded = true;

            if (event.status != Status::Ok) {
                abi::ErrorDetails* details = nullptr;
                polyglue_error_details_copy(static_cast<const abi::ErrorDetails*>(event.item.data), &details);
                throw RuntimeError(static_cast<Status>(event.status), detail::ErrorDetailsAbi::adopt(details));
            }
        }

        PyErr_SetNone(PyExc_StopAsyncIteration);
        throw Raised();
    }

    void close() {
        if (!storedEnded) {
            storedEnded = true;
            detail::RuntimeCall runtime;
            runtime.require(Unlocked::call(polyglue_stream_cancel, storedSubscription.token(), runtime.details()));
        }
    }

   private:
    static abi::Token subscribe(abi::Token source) {
        abi::Token subscription{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_stream_subscribe(source, &subscription, runtime.details()));
        return subscription;
    }

    detail::StreamOwner storedSource;
    detail::StreamOwner storedSubscription;
    Item storedItem;
    bool storedAsked = false;
    bool storedEnded = false;
};

}  // namespace polyglue::python

#endif
