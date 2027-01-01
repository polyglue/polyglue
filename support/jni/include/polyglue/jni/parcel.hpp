#ifndef POLYGLUE_JNI_PARCEL_HPP
#define POLYGLUE_JNI_PARCEL_HPP

#include <jni.h>
#include <polyglue/value.h>

#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/convert-support.hpp>
#include <polyglue/jni/convert-values.hpp>
#include <polyglue/wire/convert.hpp>
#include <polyglue/wire/reader.hpp>
#include <polyglue/wire/writer.hpp>

namespace polyglue::jni {

// Writes the values of one record or variant as bytes, which an android.os.Parcel holds. Each type adds itself while the app binary loads.
class Parcel {
   public:
    Parcel(const Parcel&) = delete;
    Parcel& operator=(const Parcel&) = delete;

    // The class of a case is inside the class of its variant and extends it, so a value is found by what it is.
    static const Parcel& of(const Environment& env, jobject value);
    static const Parcel& of(const Environment& env, jclass type);

    virtual Local<jobject> write(Environment& env, jobject value) const = 0;
    virtual Local<jobject> read(Environment& env, jbyteArray bytes) const = 0;

   protected:
    explicit Parcel(const ClassLookup& type) noexcept : storedType(type), storedNext(first) { first = this; }
    ~Parcel() = default;

   private:
    static inline const Parcel* first = nullptr;

    const ClassLookup& storedType;
    const Parcel* const storedNext;
};

template <typename T, typename Language>
class TypedParcel final : public Parcel {
   public:
    TypedParcel() noexcept : Parcel(Class<T, Language>::type()) {}

    Local<jobject> write(Environment& env, jobject value) const override {
        wire::Writer writer;
        wire::Convert<T>::write(Convert<T, Language>::read(env, value), writer);
        const auto bytes = writer.view();
        Environment result(env.get());
        return Convert<std::vector<std::uint8_t>, Language>::write(result, {bytes.data, bytes.data + bytes.size});
    }

    Local<jobject> read(Environment& env, jbyteArray bytes) const override {
        const auto held = Convert<std::vector<std::uint8_t>, Language>::read(env, bytes);
        wire::Reader reader({held.data(), held.size()});
        const auto value = wire::Convert<T>::read(reader);
        reader.finish();
        Environment result(env.get());
        return Convert<T, Language>::write(result, value);
    }
};

}  // namespace polyglue::jni

#endif
