#ifndef POLYGLUE_PYTHON_STREAM_WRITER_HPP
#define POLYGLUE_PYTHON_STREAM_WRITER_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <polyglue/async.hpp>
#include <polyglue/python/error.hpp>
#include <polyglue/python/signal.hpp>
#include <polyglue/python/unlocked.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>
#include <polyglue/stream-abi.hpp>
#include <utility>

namespace polyglue::python {

// The writing end of a stream that Python code fills. It keeps the item that waits for the demand of the reader.
class StreamWriter {
   public:
    using Item = abi::Payload (*)(PyObject* item);

    // Gives the source of the new stream to its reader.
    static StreamWriter create(Item item, abi::Token& source) {
        abi::Token producer{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_stream_create(detail::Runtime::context(), abi::streamDefaultCapacity, &producer, &source, runtime.details()));
        return StreamWriter(producer, item);
    }

    StreamWriter(StreamWriter&& other) noexcept : storedProducer(other.storedProducer.release()), storedItem(other.storedItem), storedWaiting(std::exchange(other.storedWaiting, {})) {}
    StreamWriter& operator=(StreamWriter&&) = delete;

    ~StreamWriter() { drop(); }

    void offer(PyObject* item) {
        drop();
        storedWaiting = storedItem(item);
    }

    // Whether the stream took the item. It waits for a reader that wants no item yet.
    bool push() {
        detail::RuntimeCall runtime;
        const auto status = Unlocked::call(polyglue_stream_push, storedProducer.token(), &storedWaiting, runtime.details());

        if (status == Status::NotReady) {
            return false;
        }

        runtime.require(status);
        return true;
    }

    void watch(PyObject* signal) { Signal::watch(signal, storedProducer.token(), polyglue_stream_producer_watch); }

    void onCancel(PyObject* signal) { Signal::watch(signal, storedProducer.token(), polyglue_stream_producer_cancel_watch); }

    // Ending a stream whose reader left changes nothing.
    void end() { (void)Unlocked::call(polyglue_stream_end, storedProducer.token(), Status::Ok, nullptr); }

    void fail(PyObject* exception) {
        const auto failure = Error::terminal(Error::describe(exception, ""));
        abi::ErrorDetails* details = nullptr;
        detail::Failure::publish(&details, failure);
        (void)Unlocked::call(polyglue_stream_fail, storedProducer.token(), details, nullptr);
    }

   private:
    StreamWriter(abi::Token producer, Item item) noexcept : storedProducer(producer), storedItem(item) {}

    void drop() noexcept {
        if (storedWaiting.data != nullptr) {
            storedWaiting.destroy(storedWaiting.data);
            storedWaiting = {};
        }
    }

    detail::StreamOwner storedProducer;
    Item storedItem;
    abi::Payload storedWaiting{};
};

}  // namespace polyglue::python

#endif
