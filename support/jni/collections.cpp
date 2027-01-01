#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/class.hpp>
#include <polyglue/jni/collections.hpp>
#include <polyglue/jni/member-lookup.hpp>
#include <string>

namespace polyglue::jni {

// The classes and methods of java.util that hold the elements.
struct CollectionTypes {
    using Collection = Names<"java/util/Collection">;
    using Map = Names<"java/util/Map">;
    using Entry = Names<"java/util/Map$Entry">;
    using ArrayList = Names<"java/util/ArrayList">;
    using LinkedHashSet = Names<"java/util/LinkedHashSet">;
    using LinkedHashMap = Names<"java/util/LinkedHashMap">;

    // clang-format off
    const MethodLookup toArray{Collection::type(), "toArray", [](const Environment&) { return std::string("()[Ljava/lang/Object;"); }};
    const MethodLookup add{Collection::type(), "add", [](const Environment&) { return std::string("(Ljava/lang/Object;)Z"); }};
    const MethodLookup entrySet{Map::type(), "entrySet", [](const Environment&) { return std::string("()Ljava/util/Set;"); }};
    const MethodLookup put{Map::type(), "put", [](const Environment&) { return std::string("(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;"); }};
    const MethodLookup getKey{Entry::type(), "getKey", [](const Environment&) { return std::string("()Ljava/lang/Object;"); }};
    const MethodLookup getValue{Entry::type(), "getValue", [](const Environment&) { return std::string("()Ljava/lang/Object;"); }};
    // clang-format on
    const MethodLookup newList{ArrayList::type(), "<init>", sized};
    const MethodLookup newSet{LinkedHashSet::type(), "<init>", sized};
    const MethodLookup newMap{LinkedHashMap::type(), "<init>", sized};

    static std::string sized(const Environment&) { return "(I)V"; }

    static const CollectionTypes& get() {
        static const CollectionTypes stored;
        return stored;
    }

    static Local<jobject> create(const Environment& env, const ClassLookup& type, const MethodLookup& constructor, std::size_t size) {
        const jvalue argument{.i = static_cast<jint>(size)};
        return env.created(env->NewObjectA(type.get(env).get(), constructor.get(env), &argument));
    }
};

Local<jobjectArray> Collections::elements(const Environment& env, jobject collection) {
    Environment::require(collection);
    return env.created(static_cast<jobjectArray>(env->CallObjectMethod(collection, CollectionTypes::get().toArray.get(env))));
}

Local<jobjectArray> Collections::entries(const Environment& env, jobject map) {
    Environment::require(map);
    const auto set = env.created(env->CallObjectMethod(map, CollectionTypes::get().entrySet.get(env)));
    return elements(env, set.get());
}

Local<jobject> Collections::key(const Environment& env, jobject entry) {
    return env.own(env->CallObjectMethod(entry, CollectionTypes::get().getKey.get(env)));
}

Local<jobject> Collections::value(const Environment& env, jobject entry) {
    return env.own(env->CallObjectMethod(entry, CollectionTypes::get().getValue.get(env)));
}

Local<jobject> Collections::list(const Environment& env, std::size_t size) {
    return CollectionTypes::create(env, CollectionTypes::ArrayList::type(), CollectionTypes::get().newList, size);
}

Local<jobject> Collections::set(const Environment& env, std::size_t size) {
    return CollectionTypes::create(env, CollectionTypes::LinkedHashSet::type(), CollectionTypes::get().newSet, size);
}

Local<jobject> Collections::map(const Environment& env, std::size_t size) {
    return CollectionTypes::create(env, CollectionTypes::LinkedHashMap::type(), CollectionTypes::get().newMap, size);
}

void Collections::add(const Environment& env, jobject collection, jobject element) {
    (void)env->CallBooleanMethod(collection, CollectionTypes::get().add.get(env), element);
    env.check();
}

void Collections::put(const Environment& env, jobject map, jobject key, jobject value) {
    (void)env.own(env->CallObjectMethod(map, CollectionTypes::get().put.get(env), key, value));
}

}  // namespace polyglue::jni
