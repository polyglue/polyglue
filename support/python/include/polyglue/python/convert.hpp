#ifndef POLYGLUE_PYTHON_CONVERT_HPP
#define POLYGLUE_PYTHON_CONVERT_HPP

#include <Python.h>

#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/async-callback.hpp>
#include <polyglue/bridge/enum.hpp>
#include <polyglue/bridge/record.hpp>
#include <polyglue/data-ref-abi.hpp>
#include <polyglue/data-ref.hpp>
#include <polyglue/object.hpp>
#include <polyglue/python/attachment.hpp>
#include <polyglue/python/class.hpp>
#include <polyglue/python/context.hpp>
#include <polyglue/python/import.hpp>
#include <polyglue/python/interface-link.hpp>
#include <polyglue/python/native-object.hpp>
#include <polyglue/python/number.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/temporal.hpp>
#include <polyglue/python/type-list.hpp>
#include <polyglue/python/weak.hpp>
#include <polyglue/result.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <polyglue/stream-source.hpp>
#include <polyglue/text.hpp>
#include <polyglue/uuid.hpp>
#include <polyglue/weak-ref-abi.hpp>
#include <polyglue/weak-ref.hpp>
#include <set>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace polyglue::python {

// How a type of the IDL crosses: read takes a Python object as a C++ value, and write makes a Python object. Value is the C++ type, because a callback and a type with an adapter are named by a type of their own.
template <typename T>
struct Convert;

template <typename T>
using Native = typename Convert<T>::Value;

class Check {
   public:
    static void require(bool condition) {
        if (!condition) {
            throw RuntimeError(Status::InvalidArgument);
        }
    }
};

template <>
struct Convert<void> {
    using Value = void;
};

template <std::integral T>
struct Convert<T> {
    using Value = T;
    static T read(PyObject* object, Context&) { return Number::integer<T>(object); }
    static Ref write(T value, Context&) { return Number::integer(value); }
};

template <std::floating_point T>
struct Convert<T> {
    using Value = T;
    static T read(PyObject* object, Context&) { return Number::decimal<T>(object); }
    static Ref write(T value, Context&) { return Raised::require(PyFloat_FromDouble(value)); }
};

template <>
struct Convert<bool> {
    using Value = bool;

    static bool read(PyObject* object, Context&) {
        if (PyBool_Check(object) == 0) {
            Raised::mismatch("bool", object);
        }

        return object == Py_True;
    }

    static Ref write(bool value, Context&) { return Ref::borrow(value ? Py_True : Py_False); }
};

template <typename T>
    requires std::is_enum_v<T>
struct Convert<T> {
    using Value = T;

    static T read(PyObject* object, Context&) {
        if (!Class<T>::describes(object)) {
            Raised::mismatch(Class<T>::name, object);
        }

        const auto member = Raised::require(PyObject_GetAttrString(object, "value"));
        const auto value = static_cast<T>(Number::integer<std::int32_t>(member.get()));
        Check::require(bridge::Enum<T>::contains(value));
        return value;
    }

    static Ref write(T value, Context&) {
        Check::require(bridge::Enum<T>::contains(value));
        return Raised::require(PyObject_CallOneArg(Class<T>::get(), Number::integer(static_cast<std::int32_t>(value)).get()));
    }
};

// Flags.
template <typename T>
    requires requires(T value) {
        { T::fromBits(std::uint32_t{}) } -> std::same_as<T>;
        value.bits();
    }
struct Convert<T> {
    using Value = T;

    static T read(PyObject* object, Context&) {
        if (!Class<T>::describes(object)) {
            Raised::mismatch(Class<T>::name, object);
        }

        const auto bits = Raised::require(PyObject_GetAttrString(object, "value"));
        return T::fromBits(Number::integer<std::uint32_t>(bits.get()));
    }

    static Ref write(T value, Context&) { return Raised::require(PyObject_CallOneArg(Class<T>::get(), Number::integer(value.bits()).get())); }
};

template <>
struct Convert<std::string> {
    using Value = std::string;

    static std::string read(PyObject* object, Context& context) {
        if (PyUnicode_Check(object) == 0) {
            Raised::mismatch("str", object);
        }

        Py_ssize_t size = 0;
        const char* text = PyUnicode_AsUTF8AndSize(object, &size);

        if (text == nullptr) {
            PyErr_Clear();
            throw RuntimeError(Status::InvalidArgument);
        }

        context.limits.bytes(static_cast<std::uint64_t>(size));
        return {text, static_cast<std::size_t>(size)};
    }

    static Ref write(const std::string& value, Context& context) {
        context.limits.bytes(value.size());
        detail::Text::require(value);
        return Raised::require(PyUnicode_DecodeUTF8(value.data(), static_cast<Py_ssize_t>(value.size()), "strict"));
    }
};

template <>
struct Convert<std::vector<std::uint8_t>> {
    using Value = std::vector<std::uint8_t>;

    static Value read(PyObject* object, Context& context) {
        if (PyBytes_Check(object) == 0 && PyByteArray_Check(object) == 0 && PyMemoryView_Check(object) == 0) {
            Raised::mismatch("bytes", object);
        }

        const auto bytes = Raised::require(PyBytes_FromObject(object));
        const auto size = static_cast<std::size_t>(PyBytes_GET_SIZE(bytes.get()));
        context.limits.bytes(size);
        const auto* data = reinterpret_cast<const std::uint8_t*>(PyBytes_AS_STRING(bytes.get()));
        return {data, data + size};
    }

    static Ref write(const Value& value, Context& context) {
        context.limits.bytes(value.size());
        return Raised::require(PyBytes_FromStringAndSize(reinterpret_cast<const char*>(value.data()), static_cast<Py_ssize_t>(value.size())));
    }
};

template <>
struct Convert<std::chrono::year_month_day> {
    using Value = std::chrono::year_month_day;
    static Value read(PyObject* object, Context&) { return Temporal::date(object); }
    static Ref write(Value value, Context&) { return Temporal::date(value); }
};

template <>
struct Convert<std::chrono::microseconds> {
    using Value = std::chrono::microseconds;
    static Value read(PyObject* object, Context&) { return Temporal::time(object); }
    static Ref write(Value value, Context&) { return Temporal::time(value); }
};

template <>
struct Convert<std::chrono::sys_time<std::chrono::microseconds>> {
    using Value = std::chrono::sys_time<std::chrono::microseconds>;
    static Value read(PyObject* object, Context&) { return Temporal::timestamp(object); }
    static Ref write(Value value, Context&) { return Temporal::timestamp(value); }
};

template <>
struct Convert<std::chrono::nanoseconds> {
    using Value = std::chrono::nanoseconds;
    static Value read(PyObject* object, Context&) { return Temporal::duration(object); }
    static Ref write(Value value, Context&) { return Temporal::duration(value); }
};

template <>
struct Convert<Uuid> {
    using Value = Uuid;
    using Type = Import<"uuid", "UUID">;

    static Uuid read(PyObject* object, Context&) {
        if (!Type::describes(object)) {
            Raised::mismatch("UUID", object);
        }

        const auto bytes = Raised::require(PyObject_GetAttrString(object, "bytes"));
        Uuid::Bytes result{};
        Check::require(PyBytes_Check(bytes.get()) != 0 && PyBytes_GET_SIZE(bytes.get()) == static_cast<Py_ssize_t>(result.size()));
        std::memcpy(result.data(), PyBytes_AS_STRING(bytes.get()), result.size());
        return Uuid(result);
    }

    static Ref write(const Uuid& value, Context&) {
        const auto& bytes = value.bytes();
        const auto data = Raised::require(PyBytes_FromStringAndSize(reinterpret_cast<const char*>(bytes.data()), static_cast<Py_ssize_t>(bytes.size())));
        return Raised::require(PyObject_CallFunctionObjArgs(Type::get(), Py_None, data.get(), nullptr));
    }
};

template <typename T>
struct Convert<std::optional<T>> {
    using Value = std::optional<Native<T>>;
    static Value read(PyObject* object, Context& context) { return object == Py_None ? std::nullopt : Value(Convert<T>::read(object, context)); }
    static Ref write(const Value& value, Context& context) { return value ? Convert<T>::write(*value, context) : Ref::borrow(Py_None); }
};

// A list and an array cross as a tuple, which is as immutable as the record that holds it.
template <typename T>
struct Convert<std::vector<T>> {
    using Value = std::vector<Native<T>>;

    static Value read(PyObject* object, Context& context) {
        if (PyList_Check(object) == 0 && PyTuple_Check(object) == 0) {
            Raised::mismatch("list or tuple", object);
        }

        const auto items = Raised::require(PySequence_Tuple(object));
        const auto count = PyTuple_GET_SIZE(items.get());
        measure(static_cast<std::uint64_t>(count), context);
        Value result;
        result.reserve(static_cast<std::size_t>(count));

        for (Py_ssize_t index = 0; index < count; ++index) {
            result.push_back(Convert<T>::read(PyTuple_GET_ITEM(items.get(), index), context));
        }

        return result;
    }

    static Ref write(const Value& value, Context& context) {
        measure(value.size(), context);
        auto items = Raised::require(PyTuple_New(static_cast<Py_ssize_t>(value.size())));
        Py_ssize_t index = 0;

        for (const auto& item : value) {
            PyTuple_SET_ITEM(items.get(), index++, Convert<T>::write(item, context).release());
        }

        return items;
    }

   private:
    static void measure(std::uint64_t count, Context& context) {
        if constexpr (std::is_arithmetic_v<T>) {
            context.limits.numbers(count, sizeof(T));
        } else {
            context.limits.items(count, sizeof(Native<T>));
        }
    }
};

template <typename T>
struct Convert<std::set<T>> {
    using Value = std::set<Native<T>>;

    static Value read(PyObject* object, Context& context) {
        if (!Import<"collections.abc", "Set">::describes(object)) {
            Raised::mismatch("set", object);
        }

        const auto items = Raised::require(PySequence_Tuple(object));
        const auto count = PyTuple_GET_SIZE(items.get());
        context.limits.items(static_cast<std::uint64_t>(count), sizeof(Native<T>));
        Value result;

        for (Py_ssize_t index = 0; index < count; ++index) {
            Check::require(result.insert(Convert<T>::read(PyTuple_GET_ITEM(items.get(), index), context)).second);
        }

        return result;
    }

    static Ref write(const Value& value, Context& context) {
        context.limits.items(value.size(), sizeof(Native<T>));
        auto result = Raised::require(PyFrozenSet_New(nullptr));

        for (const auto& item : value) {
            Raised::check(PySet_Add(result.get(), Convert<T>::write(item, context).get()) == 0);
        }

        Check::require(PySet_GET_SIZE(result.get()) == static_cast<Py_ssize_t>(value.size()));
        return result;
    }
};

// A map crosses as a read-only view of a dict.
template <typename Key, typename T>
struct Convert<std::map<Key, T>> {
    using Value = std::map<Native<Key>, Native<T>>;

    static Value read(PyObject* object, Context& context) {
        if (!Import<"collections.abc", "Mapping">::describes(object)) {
            Raised::mismatch("mapping", object);
        }

        const auto pairs = Raised::require(PyMapping_Items(object));
        const auto items = Raised::require(PySequence_Tuple(pairs.get()));
        const auto count = PyTuple_GET_SIZE(items.get());
        context.limits.items(static_cast<std::uint64_t>(count), sizeof(Native<Key>) + sizeof(Native<T>));
        Value result;

        for (Py_ssize_t index = 0; index < count; ++index) {
            const auto pair = Raised::require(PySequence_Tuple(PyTuple_GET_ITEM(items.get(), index)));
            Check::require(PyTuple_GET_SIZE(pair.get()) == 2);
            auto key = Convert<Key>::read(PyTuple_GET_ITEM(pair.get(), 0), context);
            Check::require(result.emplace(std::move(key), Convert<T>::read(PyTuple_GET_ITEM(pair.get(), 1), context)).second);
        }

        return result;
    }

    static Ref write(const Value& value, Context& context) {
        context.limits.items(value.size(), sizeof(Native<Key>) + sizeof(Native<T>));
        const auto result = Raised::require(PyDict_New());

        for (const auto& [key, item] : value) {
            const auto name = Convert<Key>::write(key, context);
            Raised::check(PyDict_SetItem(result.get(), name.get(), Convert<T>::write(item, context).get()) == 0);
        }

        Check::require(PyDict_GET_SIZE(result.get()) == static_cast<Py_ssize_t>(value.size()));
        return Raised::require(PyDictProxy_New(result.get()));
    }
};

template <typename T, typename E>
struct Convert<Result<T, E>> {
    using Value = Result<Native<T>, Native<E>>;
    using Success = Import<"polyglue_support.success", "Success">;
    using Failure = Import<"polyglue_support.failure", "Failure">;

    static Value read(PyObject* object, Context& context) {
        if (Failure::describes(object)) {
            return Value::failure(Convert<E>::read(Raised::require(PyObject_GetAttrString(object, "error")).get(), context));
        }

        if (!Success::describes(object)) {
            Raised::mismatch("Success or Failure", object);
        }

        if constexpr (std::is_void_v<T>) {
            return Value::success();
        } else {
            return Value::success(Convert<T>::read(Raised::require(PyObject_GetAttrString(object, "value")).get(), context));
        }
    }

    static Ref write(const Value& value, Context& context) {
        if (!value.isSuccess()) {
            return Raised::require(PyObject_CallOneArg(Failure::get(), Convert<E>::write(value.error(), context).get()));
        }

        if constexpr (std::is_void_v<T>) {
            return Raised::require(PyObject_CallOneArg(Success::get(), Py_None));
        } else {
            return Raised::require(PyObject_CallOneArg(Success::get(), Convert<T>::write(value.value(), context).get()));
        }
    }
};

// The types the members of a record convert as, which generated code names only when they differ from the C++ types.
template <typename T>
struct Members {
    template <typename... Fields>
    static TypeList<std::remove_cvref_t<decltype(std::declval<T&>().*std::declval<Fields>())>...> list(const std::tuple<Fields...>&);

    using Types = decltype(list(bridge::Record<T>::fields));
};

template <typename T>
    requires requires { typename Class<T>::Types; }
struct Members<T> {
    using Types = typename Class<T>::Types;
};

// A record converts member by member through the class of Python.
template <typename T, typename Types>
struct RecordConvert {
    using Value = T;

    static T read(PyObject* object, Context& context) {
        if (!Class<T>::describes(object)) {
            Raised::mismatch(Class<T>::name, object);
        }

        const detail::Limits::Nesting nesting(context.limits);
        return read(object, context, Types(), std::make_index_sequence<Class<T>::fields.size()>());
    }

    static Ref write(const T& value, Context& context) {
        const detail::Limits::Nesting nesting(context.limits);
        return write(value, context, Types(), std::make_index_sequence<Class<T>::fields.size()>());
    }

   private:
    // Braces read the members in order.
    template <typename... Fields, std::size_t... Index>
    static T read(PyObject* object, Context& context, TypeList<Fields...>, std::index_sequence<Index...>) {
        return T{Convert<Fields>::read(Raised::require(PyObject_GetAttrString(object, Class<T>::fields[Index])).get(), context)...};
    }

    template <typename... Fields, std::size_t... Index>
    static Ref write(const T& value, Context& context, TypeList<Fields...>, std::index_sequence<Index...>) {
        const std::array<Ref, sizeof...(Fields)> members{Convert<Fields>::write(value.*std::get<Index>(bridge::Record<T>::fields), context)...};
        const std::array<PyObject*, sizeof...(Fields) + 1> arguments{members[Index].get()..., nullptr};
        return Raised::require(PyObject_Vectorcall(Class<T>::get(), arguments.data(), 0, names()));
    }

    static PyObject* names() {
        if (storedNames == nullptr) {
            auto names = Raised::require(PyTuple_New(static_cast<Py_ssize_t>(Class<T>::fields.size())));
            Py_ssize_t index = 0;

            for (const char* field : Class<T>::fields) {
                PyTuple_SET_ITEM(names.get(), index++, Raised::require(PyUnicode_InternFromString(field)).release());
            }

            storedNames = names.release();
        }

        return storedNames;
    }

    static inline PyObject* storedNames = nullptr;
};

template <typename T>
    requires requires { bridge::Record<T>::fields; }
struct Convert<T> : RecordConvert<T, typename Members<T>::Types> {};

// An instance of a generic record with the types its members convert as, when an argument is a callback or a type with an adapter.
template <typename T, typename... Fields>
struct Shape {};

template <typename T, typename... Fields>
struct Convert<Shape<T, Fields...>> : RecordConvert<T, TypeList<Fields...>> {};

template <typename T>
struct IsVariant : std::false_type {};

template <typename... Cases>
struct IsVariant<std::variant<Cases...>> : std::true_type {};

// The types the values of the cases convert as. A case without a value is void.
template <typename T>
struct CaseTypes {
    template <typename Case>
    static auto type() {
        if constexpr (requires(Case item) { item.value; }) {
            return std::type_identity<decltype(Case::value)>();
        } else {
            return std::type_identity<void>();
        }
    }

    template <typename... Cases>
    static TypeList<typename decltype(type<Cases>())::type...> list(const std::variant<Cases...>*);

    using Types = decltype(list(static_cast<const decltype(T::value)*>(nullptr)));
};

template <typename T>
    requires requires { typename Class<T>::Types; }
struct CaseTypes<T> {
    using Types = typename Class<T>::Types;
};

template <typename T>
    requires IsVariant<decltype(T::value)>::value
struct Convert<T> {
    using Value = T;

    static T read(PyObject* object, Context& context) {
        const detail::Limits::Nesting nesting(context.limits);
        return read(object, context, typename CaseTypes<T>::Types());
    }

    static Ref write(const T& value, Context& context) {
        const detail::Limits::Nesting nesting(context.limits);
        return write(value, context, typename CaseTypes<T>::Types());
    }

   private:
    // Tries the cases in the order of the IDL.
    template <std::size_t Index = 0, typename Case, typename... Rest>
    static T read(PyObject* object, Context& context, TypeList<Case, Rest...>) {
        using Alternative = std::variant_alternative_t<Index, decltype(T::value)>;
        const auto matches = PyObject_IsInstance(object, Class<T>::template type<Index>());
        Raised::check(matches >= 0);

        if (matches == 1) {
            if constexpr (std::is_void_v<Case>) {
                return T{Alternative{}};
            } else {
                return T{Alternative{Convert<Case>::read(Raised::require(PyObject_GetAttrString(object, "value")).get(), context)}};
            }
        }

        if constexpr (sizeof...(Rest) > 0) {
            return read<Index + 1>(object, context, TypeList<Rest...>());
        } else {
            Raised::mismatch(Class<T>::name, object);
        }
    }

    template <typename... Cases>
    static Ref write(const T& value, Context& context, TypeList<Cases...>) {
        Ref result;
        // clang-format off
        [&]<std::size_t... Index>(std::index_sequence<Index...>) {
            (void)((value.value.index() == Index && (result = writeCase<Index, Cases>(value, context), true)) || ...);
        }(std::index_sequence_for<Cases...>());
        // clang-format on
        return result;
    }

    template <std::size_t Index, typename Case>
    static Ref writeCase(const T& value, Context& context) {
        PyObject* type = Class<T>::template type<Index>();

        if constexpr (std::is_void_v<Case>) {
            return Raised::require(PyObject_CallNoArgs(type));
        } else {
            return Raised::require(PyObject_CallOneArg(type, Convert<Case>::write(std::get<Index>(value.value).value, context).get()));
        }
    }
};

template <typename T>
struct Convert<std::shared_ptr<T>> {
    using Value = std::shared_ptr<T>;

    static Value read(PyObject* object, Context&) {
        const auto owner = InterfaceLink<T>::get().lend(object);
        return detail::Object<T>::open(owner.token());
    }

    static Ref write(const Value& value, Context&) { return InterfaceLink<T>::get().receive(detail::Object<T>::bind(value)); }
};

template <typename T>
struct Convert<WeakRef<T>> {
    using Value = WeakRef<T>;
    using Type = Import<"polyglue_support.weak_ref", "PolyGlueWeakRef">;

    static Value read(PyObject* object, Context&) {
        if (!Type::describes(object)) {
            Raised::mismatch("PolyGlueWeakRef", object);
        }

        return detail::WeakRefAbi::retain<T>(NativeObject::value<Weak>(object).owner.token());
    }

    static Ref write(const Value& value, Context&) {
        auto owner = detail::WeakRefAbi::bind(value);
        Attachment::hold(owner.token());
        return NativeObject::create(Type::get(), Weak{std::move(owner), &InterfaceLink<T>::get()});
    }
};

// The object of shared bytes owns one ticket of them.
template <>
struct Convert<DataRef> {
    using Value = DataRef;
    using Type = Import<"polyglue_support.data", "PolyGlueData">;

    static DataRef read(PyObject* object, Context&) { return detail::DataRefAbi::retain(token(object)); }

    static Ref write(const DataRef& value, Context&) {
        Check::require(static_cast<bool>(value));
        return adopt(detail::DataOwner::retain(detail::DataRefAbi::token(value)));
    }

    static abi::Token token(PyObject* object) {
        if (!Type::describes(object)) {
            Raised::mismatch("PolyGlueData", object);
        }

        return NativeObject::value<detail::DataOwner>(object).token();
    }

    static Ref adopt(detail::DataOwner owner) { return NativeObject::create(Type::get(), std::move(owner)); }
};

}  // namespace polyglue::python

#endif
