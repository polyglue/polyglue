#ifndef POLYGLUE_JNI_STREAM_WRITER_HPP
#define POLYGLUE_JNI_STREAM_WRITER_HPP

#include <jni.h>
#include <polyglue/bridge.h>

#include <memory>
#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/convert.hpp>
#include <polyglue/jni/member-lookup.hpp>
#include <polyglue/jni/native.hpp>
#include <polyglue/jni/stream-reader.hpp>
#include <polyglue/stream-abi.hpp>
#include <polyglue/stream-source.hpp>
#include <polyglue/value-size.hpp>
#include <string>

namespace polyglue::jni {

// The native part of a StreamSink: the writing end of a stream that a Kotlin or Java implementation fills.
class StreamWriter : public Native {
   public:
    explicit StreamWriter(abi::Token producer) noexcept : storedToken(producer), storedProducer(producer) {}

    void release() noexcept final { const StreamTicket released(storedProducer.release()); }

    // Returns the status of the stream: taken, not ready for another item, or over.
    abi::Status offer(Environment& env, jobject item);
    void watch(const Environment& env, jobject ready, bool departure);
    void end(abi::Status status) noexcept;
    void fail(const RuntimeError& error) noexcept;

    // Creates a stream, starts the code of the language that fills it from its flow and returns the source.
    static abi::Token fill(const Environment& env, const char* flows, const char* type, jobject flow, std::unique_ptr<StreamWriter> (*create)(abi::Token producer));

   protected:
    // The item as C++ keeps it in the stream.
    virtual abi::Payload convert(Environment& env, jobject item) const = 0;

   private:
    const abi::Token storedToken;
    StreamTicket storedProducer;
};

template <typename T, typename Language>
class TypedStreamWriter final : public StreamWriter {
   public:
    using Value = typename Convert<T, Language>::Value;
    using StreamWriter::StreamWriter;

    static std::unique_ptr<StreamWriter> create(abi::Token producer) { return std::make_unique<TypedStreamWriter>(producer); }

   protected:
    abi::Payload convert(Environment& env, jobject item) const override {
        auto value = std::make_unique<Value>(Convert<T, Language>::readObject(env, item));
        const auto size = detail::ValueSize::of(*value);
        return {value.release(), TypedStreamWriter::destroy, size};
    }

   private:
    static void POLYGLUE_CALL destroy(void* value) noexcept { const std::unique_ptr<Value> owned(static_cast<Value*>(value)); }
};

// A stream is the flow of its language.
template <typename T, typename Language>
struct Convert<StreamSource<T>, Language> : ConvertObject<Convert<StreamSource<T>, Language>> {
    using Item = typename Convert<T, Language>::Value;
    using Value = StreamSource<Item>;

    static std::string descriptor(const Environment&) { return Language::flow; }

    static Value read(Environment& env, jobject value) {
        Environment::require(value);
        return detail::StreamAbi::adopt<Item>(StreamWriter::fill(env, Language::flows, Language::flow, value, TypedStreamWriter<T, Language>::create));
    }

    static Local<jobject> write(Environment& env, Value value) { return StreamReader::flow<Language>(env, std::make_unique<TypedStreamReader<T, Language>>(detail::StreamAbi::release(value))); }
};

}  // namespace polyglue::jni

#endif
