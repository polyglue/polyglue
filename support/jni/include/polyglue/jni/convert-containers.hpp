#ifndef POLYGLUE_JNI_CONVERT_CONTAINERS_HPP
#define POLYGLUE_JNI_CONVERT_CONTAINERS_HPP

#include <jni.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/jni/collections.hpp>
#include <polyglue/jni/convert.hpp>
#include <polyglue/result.hpp>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue::jni {

// An optional number is an object, and any other optional value is null when it is absent.
template <typename T, typename Language>
struct Convert<std::optional<T>, Language> {
    using Item = Convert<T, Language>;
    using Value = std::optional<typename Item::Value>;
    using Direct = jobject;
    static constexpr bool object = std::is_same_v<typename Item::Direct, jobject>;

    static std::string descriptor(const Environment& env) {
        if constexpr (object) {
            return Item::descriptor(env);
        } else {
            return Item::objectDescriptor(env);
        }
    }

    static std::string objectDescriptor(const Environment& env) { return Item::objectDescriptor(env); }

    static Value read(Environment& env, jobject value) {
        if constexpr (object) {
            return value == nullptr ? Value() : Value(Item::read(env, value));
        } else {
            return readObject(env, value);
        }
    }

    static Local<jobject> write(Environment& env, const Value& value) {
        if constexpr (object) {
            return value ? Local<jobject>(Item::write(env, *value)) : Local<jobject>();
        } else {
            return writeObject(env, value);
        }
    }

    static Value readObject(Environment& env, jobject value) { return value == nullptr ? Value() : Value(Item::readObject(env, value)); }
    static Local<jobject> writeObject(Environment& env, const Value& value) { return value ? Local<jobject>(Item::writeObject(env, *value)) : Local<jobject>(); }
};

template <typename T, typename Language>
struct ConvertList : ConvertObject<ConvertList<T, Language>> {
    using Item = Convert<T, Language>;
    using Value = std::vector<typename Item::Value>;

    static std::string descriptor(const Environment&) { return "Ljava/util/List;"; }

    static Value read(Environment& env, jobject value) {
        const auto elements = Collections::elements(env, value);
        const auto count = static_cast<std::size_t>(env->GetArrayLength(elements.get()));
        env.limits.items(count, sizeof(typename Item::Value));
        Value result;
        result.reserve(count);
        // clang-format off
        Collections::each(env, elements, [&](jobject element) { result.push_back(Item::readObject(env, element)); });
        // clang-format on
        return result;
    }

    static Local<jobject> write(Environment& env, const Value& value) {
        env.limits.items(value.size(), sizeof(typename Item::Value));
        auto result = Collections::list(env, value.size());

        for (const auto& item : value) {
            const Local<jobject> element = Item::writeObject(env, item);
            Collections::add(env, result.get(), element.get());
        }

        return result;
    }
};

template <typename T, typename Language>
struct Convert<std::vector<T>, Language> : ConvertList<T, Language> {};

template <typename T, typename Language>
struct Convert<List<T>, Language> : ConvertList<T, Language> {};

template <typename T, typename Language>
struct Convert<std::set<T>, Language> : ConvertObject<Convert<std::set<T>, Language>> {
    using Item = Convert<T, Language>;
    using Value = std::set<typename Item::Value>;

    static std::string descriptor(const Environment&) { return "Ljava/util/Set;"; }

    static Value read(Environment& env, jobject value) {
        const auto elements = Collections::elements(env, value);
        env.limits.items(static_cast<std::uint64_t>(env->GetArrayLength(elements.get())), sizeof(typename Item::Value));
        Value result;
        // clang-format off
        Collections::each(env, elements, [&](jobject element) {
            if (!result.insert(Item::readObject(env, element)).second) {
                Environment::refuse("A set holds a value twice");
            }
        });
        // clang-format on
        return result;
    }

    static Local<jobject> write(Environment& env, const Value& value) {
        env.limits.items(value.size(), sizeof(typename Item::Value));
        auto result = Collections::set(env, value.size() * 2);

        for (const auto& item : value) {
            const Local<jobject> element = Item::writeObject(env, item);
            Collections::add(env, result.get(), element.get());
        }

        return result;
    }
};

template <typename K, typename T, typename Language>
struct Convert<std::map<K, T>, Language> : ConvertObject<Convert<std::map<K, T>, Language>> {
    using Key = Convert<K, Language>;
    using Item = Convert<T, Language>;
    using Value = std::map<typename Key::Value, typename Item::Value>;

    static std::string descriptor(const Environment&) { return "Ljava/util/Map;"; }

    static Value read(Environment& env, jobject value) {
        const auto entries = Collections::entries(env, value);
        env.limits.items(static_cast<std::uint64_t>(env->GetArrayLength(entries.get())), sizeof(typename Key::Value) + sizeof(typename Item::Value));
        Value result;
        // clang-format off
        Collections::each(env, entries, [&](jobject entry) {
            const auto name = Collections::key(env, entry);
            const auto item = Collections::value(env, entry);
            auto key = Key::readObject(env, name.get());

            if (!result.emplace(std::move(key), Item::readObject(env, item.get())).second) {
                Environment::refuse("A map holds a key twice");
            }
        });
        // clang-format on
        return result;
    }

    static Local<jobject> write(Environment& env, const Value& value) {
        env.limits.items(value.size(), sizeof(typename Key::Value) + sizeof(typename Item::Value));
        auto result = Collections::map(env, value.size() * 2);

        for (const auto& [name, item] : value) {
            const Local<jobject> key = Key::writeObject(env, name);
            const Local<jobject> element = Item::writeObject(env, item);
            Collections::put(env, result.get(), key.get(), element.get());
        }

        return result;
    }
};

// An array of a primitive type, whose numbers cross at once.
template <typename T, typename Language>
struct ConvertArray : ConvertObject<ConvertArray<T, Language>> {
    using Value = std::vector<T>;
    using Element = typename Scalar<T, Language>::Direct;
    using Functions = Primitive<Element>;
    using ArrayType = typename Functions::Array;

    static std::string descriptor(const Environment&) { return std::string("[") + Functions::descriptor; }

    static Value read(Environment& env, jobject value) {
        Environment::require(value);
        const auto array = static_cast<ArrayType>(value);
        const auto count = env->GetArrayLength(array);
        env.limits.bytes(static_cast<std::uint64_t>(count) * sizeof(T));
        const auto elements = std::make_unique<Element[]>(static_cast<std::size_t>(count));
        (env.get()->*Functions::getRegion)(array, 0, count, elements.get());
        env.check();
        Value result(static_cast<std::size_t>(count));
        // clang-format off
        std::transform(elements.get(), elements.get() + count, result.begin(), [&](Element element) { return Convert<T, Language>::read(env, element); });
        // clang-format on
        return result;
    }

    static Local<jobject> write(Environment& env, const Value& value) {
        env.limits.bytes(value.size() * sizeof(T));
        const auto count = static_cast<jsize>(value.size());
        const auto elements = std::make_unique<Element[]>(value.size());
        // clang-format off
        std::transform(value.begin(), value.end(), elements.get(), [&](T element) { return Convert<T, Language>::write(env, element); });
        // clang-format on
        auto result = env.created((env.get()->*Functions::newArray)(count));
        (env.get()->*Functions::setRegion)(result.get(), 0, count, elements.get());
        env.check();
        return result;
    }
};

template <typename T, typename Language>
struct Convert<Array<T>, Language> : ConvertArray<T, Language> {};

// Kotlin gives an array of unsigned numbers a class, which only a list or a lambda holds as an object.
template <typename T>
    requires std::is_unsigned_v<T> && (!std::is_same_v<T, bool>)
struct Convert<Array<T>, Kotlin> : ConvertArray<T, Kotlin> {
    using Plain = ConvertArray<T, Kotlin>;

    static std::string objectDescriptor(const Environment&) { return type().descriptor(); }

    static typename Plain::Value readObject(Environment& env, jobject value) {
        // clang-format off
        static const MethodLookup unwrap(type(), "unbox-impl", [](const Environment& scope) { return "()" + Plain::descriptor(scope); });
        // clang-format on
        Environment::require(value);
        const auto array = env.created(env->CallObjectMethod(value, unwrap.get(env)));
        return Plain::read(env, array.get());
    }

    static Local<jobject> writeObject(Environment& env, const typename Plain::Value& value) {
        // clang-format off
        static const StaticMethodLookup wrap(type(), "box-impl", [](const Environment& scope) { return "(" + Plain::descriptor(scope) + ")" + type().descriptor(); });
        // clang-format on
        const auto array = Plain::write(env, value);
        return env.created(env->CallStaticObjectMethod(type().get(env).get(), wrap.get(env), array.get()));
    }

   private:
    static const ClassLookup& type() {
        if constexpr (sizeof(T) == 1) {
            return Names<"kotlin/UByteArray">::type();
        } else if constexpr (sizeof(T) == 2) {
            return Names<"kotlin/UShortArray">::type();
        } else if constexpr (sizeof(T) == 4) {
            return Names<"kotlin/UIntArray">::type();
        } else {
            return Names<"kotlin/ULongArray">::type();
        }
    }
};

template <>
struct Convert<Array<std::uint64_t>, Java> : ConvertObject<Convert<Array<std::uint64_t>, Java>> {
    using Value = std::vector<std::uint64_t>;

    static std::string descriptor(const Environment&) { return "[Ljava/math/BigInteger;"; }
    static Value read(Environment& env, jobject value);
    static Local<jobject> write(Environment& env, const Value& value);
};

// The value of an operation that returns nothing.
template <typename Language>
struct ConvertUnit {
    static Local<jobject> write(const Environment& env) {
        if constexpr (Language::unit == nullptr) {
            return {};
        } else {
            static const ClassLookup type(Language::unit);
            // clang-format off
            static const StaticFieldLookup instance(type, "INSTANCE", [](const Environment&) { return type.descriptor(); });
            // clang-format on
            return env.created(env->GetStaticObjectField(type.get(env).get(), instance.get(env)));
        }
    }
};

// A result is one of two classes, which hold the value or the error as an object.
template <typename T, typename E, typename Language>
struct Convert<Result<T, E>, Language> : ConvertObject<Convert<Result<T, E>, Language>> {
    using Error = Convert<E, Language>;

    template <typename Item>
    struct ValueOf {
        using Type = typename Convert<Item, Language>::Value;
    };

    template <typename Item>
        requires std::is_void_v<Item>
    struct ValueOf<Item> {
        using Type = void;
    };

    using Value = Result<typename ValueOf<T>::Type, typename Error::Value>;

    static std::string descriptor(const Environment&) { return std::string("L") + Language::result + ";"; }

    static Value read(Environment& env, jobject value) {
        Environment::require(value);

        if (failure().type.holds(env, value)) {
            const auto error = env.own(env->GetObjectField(value, failure().field.get(env)));
            return Value::failure(Error::readObject(env, error.get()));
        }

        if constexpr (std::is_void_v<T>) {
            return Value::success();
        } else {
            const auto item = env.own(env->GetObjectField(value, success().field.get(env)));
            return Value::success(Convert<T, Language>::readObject(env, item.get()));
        }
    }

    static Local<jobject> write(Environment& env, const Value& value) {
        if (!value.isSuccess()) {
            return failure().create(env, Error::writeObject(env, value.error()));
        }

        if constexpr (std::is_void_v<T>) {
            return success().create(env, ConvertUnit<Language>::write(env));
        } else {
            return success().create(env, Convert<T, Language>::writeObject(env, value.value()));
        }
    }

   private:
    struct Branch {
        explicit Branch(const char* name, const char* member) : type(std::string(Language::result) + name), field(type, member, held), constructor(type, "<init>", constructed) {}

        static std::string held(const Environment&) { return "Ljava/lang/Object;"; }
        static std::string constructed(const Environment&) { return "(Ljava/lang/Object;)V"; }

        Local<jobject> create(const Environment& env, const Local<jobject>& value) const { return env.created(env->NewObject(type.get(env).get(), constructor.get(env), value.get())); }

        const ClassLookup type;
        const FieldLookup field;
        const MethodLookup constructor;
    };

    static const Branch& success() {
        static const Branch stored("$Success", "value");
        return stored;
    }

    static const Branch& failure() {
        static const Branch stored("$Failure", "error");
        return stored;
    }
};

// The field of a generic record holds an object of any class.
template <typename T, typename Language>
struct Convert<Erased<T>, Language> {
    using Item = Convert<T, Language>;
    using Value = typename Item::Value;
    using Direct = jobject;

    static std::string descriptor(const Environment&) { return "Ljava/lang/Object;"; }
    static std::string objectDescriptor(const Environment& env) { return descriptor(env); }
    static auto read(Environment& env, jobject value) { return Item::readObject(env, value); }
    static auto write(Environment& env, const Value& value) { return Item::writeObject(env, value); }
    static auto readObject(Environment& env, jobject value) { return read(env, value); }
    static auto writeObject(Environment& env, const Value& value) { return write(env, value); }
};

}  // namespace polyglue::jni

#endif
