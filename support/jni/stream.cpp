#include <memory>
#include <polyglue/failure.hpp>
#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/errors.hpp>
#include <polyglue/jni/machine.hpp>
#include <polyglue/jni/native-function.hpp>
#include <polyglue/jni/result-check.hpp>
#include <polyglue/jni/signal.hpp>
#include <polyglue/jni/stream-reader.hpp>
#include <polyglue/jni/stream-writer.hpp>
#include <polyglue/jni/text.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <string>

namespace polyglue::jni {

void StreamReader::release() noexcept {
    const StreamTicket source(storedSource.release());
    const StreamTicket subscription(storedSubscription.release());
}

void StreamReader::subscribe() {
    const StreamTicket source(storedSource.release());
    abi::Token subscription{};
    detail::RuntimeCall runtime;
    runtime.require(polyglue_stream_subscribe(source.token(), &subscription, runtime.details()));
    storedSubscription = StreamTicket(subscription);
    Machine::hold(subscription);
}

void StreamReader::request(std::uint64_t count) {
    detail::RuntimeCall runtime;
    runtime.require(polyglue_stream_request(storedSubscription.token(), count, runtime.details()));
}

jobject StreamReader::next(Environment& env, jobject pending, jobject end) {
    abi::StreamEvent event{};
    detail::RuntimeCall runtime;
    const auto status = polyglue_stream_pull(storedSubscription.token(), &event, runtime.details());

    if (status == Status::NotReady) {
        return env->NewLocalRef(pending);
    }

    runtime.require(status);
    const std::unique_ptr<void, abi::Destroy> item(event.item.data, event.item.destroy);

    if (event.kind == abi::streamItem) {
        // clang-format off
        return ResultCheck::run([&] { return convert(env, item.get()).release(); });
        // clang-format on
    }

    if (event.status != Status::Ok) {
        abi::ErrorDetails* details = nullptr;
        polyglue_error_details_copy(static_cast<const abi::ErrorDetails*>(item.get()), &details);
        throw detail::Failure::adopt(event.status, details);
    }

    return env->NewLocalRef(end);
}

void StreamReader::watch(const Environment& env, jobject ready) {
    Signal::watch(env, storedSubscription.token(), ready, polyglue_stream_watch);
}

void StreamReader::cancel() noexcept {
    (void)polyglue_stream_cancel(storedSubscription.token(), nullptr);
}

Local<jobject> StreamReader::flow(const Environment& env, const char* flows, const char* type, std::unique_ptr<StreamReader> reader) {
    static const ClassLookup streams("polyglue/support/NativeStream");
    static const MethodLookup constructor(streams, "<init>", constructorSignature);
    Machine::hold(reader->storedSource.token());
    const auto stream = wrap(env, streams, constructor, std::move(reader));
    const auto owner = Machine::find(env, flows);
    const auto method = env->GetStaticMethodID(owner.get(), "read", ("(Lpolyglue/support/NativeStream;)" + std::string(type)).c_str());
    env.check();
    return env.created(env->CallStaticObjectMethod(owner.get(), method, stream.get()));
}

abi::Status StreamWriter::offer(Environment& env, jobject item) {
    // clang-format off
    auto payload = ResultCheck::run([&] { return convert(env, item); });
    // clang-format on
    const auto status = polyglue_stream_push(storedToken, &payload, nullptr);

    // A stream that did not take the item leaves it here.
    if (payload.data != nullptr) {
        payload.destroy(payload.data);
    }

    return status;
}

void StreamWriter::watch(const Environment& env, jobject ready, bool departure) {
    Signal::watch(env, storedToken, ready, departure ? polyglue_stream_producer_cancel_watch : polyglue_stream_producer_watch);
}

void StreamWriter::end(abi::Status status) noexcept {
    (void)polyglue_stream_end(storedToken, status, nullptr);
}

void StreamWriter::fail(const RuntimeError& error) noexcept {
    abi::ErrorDetails* details = nullptr;
    detail::Failure::publish(&details, error);

    if (details == nullptr || polyglue_stream_fail(storedToken, details, nullptr) != Status::Ok) {
        end(error.status());
    }
}

abi::Token StreamWriter::fill(const Environment& env, const char* flows, const char* type, jobject flow, std::unique_ptr<StreamWriter> (*create)(abi::Token producer)) {
    abi::Token producer{};
    abi::Token source{};
    detail::RuntimeCall runtime;
    runtime.require(polyglue_stream_create(detail::Runtime::context(), abi::streamDefaultCapacity, &producer, &source, runtime.details()));
    StreamTicket owned(source);
    StreamTicket writing(producer);
    auto writer = create(producer);
    (void)writing.release();

    static const ClassLookup sinks("polyglue/support/StreamSink");
    static const MethodLookup constructor(sinks, "<init>", constructorSignature);
    const auto sink = wrap(env, sinks, constructor, std::move(writer));
    const auto owner = Machine::find(env, flows);
    const auto method = env->GetStaticMethodID(owner.get(), "write", ("(" + std::string(type) + "Lpolyglue/support/StreamSink;)V").c_str());
    env.check();
    env->CallStaticVoidMethod(owner.get(), method, flow, sink.get());
    env.check();
    return owned.release();
}

}  // namespace polyglue::jni

using polyglue::jni::Environment;
using polyglue::jni::Errors;
using polyglue::jni::Native;
using polyglue::jni::NativeFunction;
using polyglue::jni::StreamReader;
using polyglue::jni::StreamWriter;

// clang-format off
extern "C" {

JNIEXPORT void JNICALL Java_polyglue_support_NativeStream_subscribe(JNIEnv* jni, jobject self) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<StreamReader>(env, self).subscribe(); });
}

JNIEXPORT void JNICALL Java_polyglue_support_NativeStream_request(JNIEnv* jni, jobject self, jlong count) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<StreamReader>(env, self).request(static_cast<std::uint64_t>(count)); });
}

JNIEXPORT jobject JNICALL Java_polyglue_support_NativeStream_next(JNIEnv* jni, jobject self, jobject pending, jobject end) {
    return NativeFunction::run(jni, [&](Environment& env) { return Native::self<StreamReader>(env, self).next(env, pending, end); });
}

JNIEXPORT void JNICALL Java_polyglue_support_NativeStream_watch(JNIEnv* jni, jobject self, jobject ready) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<StreamReader>(env, self).watch(env, ready); });
}

JNIEXPORT void JNICALL Java_polyglue_support_NativeStream_cancel(JNIEnv* jni, jobject self) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<StreamReader>(env, self).cancel(); });
}

JNIEXPORT jint JNICALL Java_polyglue_support_StreamSink_nativeOffer(JNIEnv* jni, jobject self, jobject item) {
    return NativeFunction::run(jni, [&](Environment& env) { return static_cast<jint>(Native::self<StreamWriter>(env, self).offer(env, item)); });
}

JNIEXPORT void JNICALL Java_polyglue_support_StreamSink_watch(JNIEnv* jni, jobject self, jobject ready) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<StreamWriter>(env, self).watch(env, ready, false); });
}

JNIEXPORT void JNICALL Java_polyglue_support_StreamSink_onCancel(JNIEnv* jni, jobject self, jobject stop) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<StreamWriter>(env, self).watch(env, stop, true); });
}

JNIEXPORT void JNICALL Java_polyglue_support_StreamSink_nativeEnd(JNIEnv* jni, jobject self, jint status) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<StreamWriter>(env, self).end(static_cast<polyglue::abi::Status>(status)); });
}

JNIEXPORT void JNICALL Java_polyglue_support_StreamSink_nativeFail(JNIEnv* jni, jobject self, jthrowable failure) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<StreamWriter>(env, self).fail(Errors::read(env, failure)); });
}

}
// clang-format on
