#ifndef POLYGLUE_JNI_STREAM_READER_HPP
#define POLYGLUE_JNI_STREAM_READER_HPP

#include <jni.h>
#include <polyglue/bridge.h>

#include <cstdint>
#include <memory>
#include <polyglue/jni/convert.hpp>
#include <polyglue/jni/native.hpp>
#include <polyglue/owner.hpp>
#include <utility>

namespace polyglue::jni {

// Owns one end of a stream.
using StreamTicket = detail::Ticket<nullptr, polyglue_stream_release>;

// The native part of a NativeStream: the reading end of a stream that Kotlin or Java code collects.
class StreamReader : public Native {
   public:
    // Holds the source until somebody reads it.
    explicit StreamReader(abi::Token source) noexcept : storedSource(source) {}

    void release() noexcept final;

    // A stream has one reader, so subscribing twice fails.
    void subscribe();
    void request(std::uint64_t count);

    // The next item. Pending and end are the objects that say that none is there yet and that the stream is over.
    jobject next(Environment& env, jobject pending, jobject end);
    void watch(const Environment& env, jobject ready);
    void cancel() noexcept;

    template <typename Language>
    static Local<jobject> flow(const Environment& env, std::unique_ptr<StreamReader> reader) {
        return flow(env, Language::flows, Language::flow, std::move(reader));
    }

   protected:
    virtual Local<jobject> convert(Environment& env, void* item) const = 0;

   private:
    static Local<jobject> flow(const Environment& env, const char* flows, const char* type, std::unique_ptr<StreamReader> reader);

    StreamTicket storedSource;
    StreamTicket storedSubscription;
};

template <typename T, typename Language>
class TypedStreamReader final : public StreamReader {
   public:
    using StreamReader::StreamReader;

   protected:
    Local<jobject> convert(Environment& env, void* item) const override { return Convert<T, Language>::writeObject(env, std::move(*static_cast<typename Convert<T, Language>::Value*>(item))); }
};

}  // namespace polyglue::jni

#endif
