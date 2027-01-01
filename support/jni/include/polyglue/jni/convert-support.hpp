#ifndef POLYGLUE_JNI_CONVERT_SUPPORT_HPP
#define POLYGLUE_JNI_CONVERT_SUPPORT_HPP

#include <jni.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <polyglue/c/convert.hpp>
#include <polyglue/data-loan.hpp>
#include <polyglue/data-ref-abi.hpp>
#include <polyglue/jni/convert.hpp>
#include <polyglue/jni/data.hpp>
#include <polyglue/jni/loan.hpp>
#include <polyglue/uuid.hpp>
#include <span>
#include <string>
#include <type_traits>

namespace polyglue::jni {

// The names JNI has for the types of java.time.
struct TimeTypes {
    static std::string descriptor(const Environment& env, const char* type);
};

// A type of java.time, which TimeValues converts to and from the number that crosses.
template <typename T, typename Raw, bridge::Name Type, bridge::Name From, bridge::Name To>
struct ConvertTime : ConvertObject<ConvertTime<T, Raw, Type, From, To>> {
    using Value = T;
    using Values = Names<"polyglue/support/TimeValues">;

    static std::string descriptor(const Environment& env) { return TimeTypes::descriptor(env, Type.text); }

    static T read(Environment& env, jobject value) {
        // clang-format off
        static const StaticMethodLookup from(Values::type(), From.text, [](const Environment& scope) { return "(" + descriptor(scope) + ")" + Primitive<Raw>::descriptor; });
        // clang-format on
        Environment::require(value);
        const jvalue argument{.l = value};
        const auto raw = (env.get()->*Primitive<Raw>::staticCall)(Values::type().get(env).get(), from.get(env), &argument);
        env.check();
        return c::Convert<T>::read(raw, env.limits);
    }

    static Local<jobject> write(Environment& env, const T& value) {
        // clang-format off
        static const StaticMethodLookup to(Values::type(), To.text, [](const Environment& scope) { return std::string("(") + Primitive<Raw>::descriptor + ")" + descriptor(scope); });
        // clang-format on
        c::Memory memory;
        jvalue argument{};
        argument.*Primitive<Raw>::argument = static_cast<Raw>(c::Convert<T>::view(value, memory));
        return env.created(env->CallStaticObjectMethodA(Values::type().get(env).get(), to.get(env), &argument));
    }
};

template <typename Language>
struct Convert<std::chrono::year_month_day, Language> : ConvertTime<std::chrono::year_month_day, jint, "LocalDate", "fromDate", "toDate"> {};
template <typename Language>
struct Convert<std::chrono::microseconds, Language> : ConvertTime<std::chrono::microseconds, jlong, "LocalTime", "fromTime", "toTime"> {};
template <typename Language>
struct Convert<std::chrono::sys_time<std::chrono::microseconds>, Language> : ConvertTime<std::chrono::sys_time<std::chrono::microseconds>, jlong, "Instant", "fromInstant", "toInstant"> {};
template <typename Language>
struct Convert<std::chrono::nanoseconds, Language> : ConvertTime<std::chrono::nanoseconds, jlong, "Duration", "fromDuration", "toDuration"> {};

struct ConvertUuid : ConvertObject<ConvertUuid> {
    using Value = Uuid;

    static std::string descriptor(const Environment&) { return "Ljava/util/UUID;"; }
    static Uuid read(const Environment& env, jobject value);
    static Local<jobject> write(const Environment& env, const Uuid& value);
};

template <typename Language>
struct Convert<Uuid, Language> : ConvertUuid {};

struct ConvertData : ConvertObject<ConvertData> {
    using Value = DataRef;

    static std::string descriptor(const Environment&) { return "Lpolyglue/support/PolyGlueData;"; }
    static DataRef read(const Environment& env, jobject value) { return detail::DataRefAbi::retain(Data::token(env, value)); }
    static Local<jobject> write(const Environment& env, const DataRef& value) { return Data::wrap(env, detail::DataRefAbi::token(value)); }
};

template <typename Language>
struct Convert<DataRef, Language> : ConvertData {};

// The bytes that C++ lends to an implementation, which can use them until it returns.
template <typename View>
class Borrowed {
   public:
    Borrowed(const Environment& env, View view) : storedLoan(std::make_unique<detail::DataLoan>(view)) {
        if (storedLoan->status() != Status::Ok) {
            throw RuntimeError(storedLoan->status());
        }

        storedObject = Data::borrow(env, storedLoan->owner());
    }

    jobject get() const noexcept { return storedObject.get(); }

   private:
    std::unique_ptr<detail::DataLoan> storedLoan;
    Local<jobject> storedObject;
};

template <typename Byte, typename Language>
    requires std::is_same_v<std::remove_const_t<Byte>, std::uint8_t>
struct Convert<std::span<Byte>, Language> {
    using Value = std::span<Byte>;
    using Direct = jobject;
    using View = std::conditional_t<std::is_const_v<Byte>, abi::BytesView, abi::MutableBytesView>;

    static std::string descriptor(const Environment& env) { return ConvertData::descriptor(env); }
    static std::string objectDescriptor(const Environment& env) { return descriptor(env); }
    static Loan<Byte> read(const Environment& env, jobject value) { return Loan<Byte>(Data::token(env, value)); }
    static Borrowed<View> write(const Environment& env, std::span<Byte> value) { return Borrowed<View>(env, View{value.data(), value.size()}); }
    static Borrowed<View> writeObject(const Environment& env, std::span<Byte> value) { return write(env, value); }
};

}  // namespace polyglue::jni

#endif
