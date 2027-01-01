#ifndef CONFORMANCE_PAIRS_CPP_MODEL_EQUALITY_HPP
#define CONFORMANCE_PAIRS_CPP_MODEL_EQUALITY_HPP

#include <polyglue/result.hpp>
#include <type_traits>

namespace conformance::pairs {

// Compares two values of the module, also the results, which have no comparison of their own.
class CppModelEquality {
   public:
    template <typename T>
    static bool same(const T& left, const T& right) {
        return left == right;
    }

    template <typename T, typename E>
    static bool same(const polyglue::Result<T, E>& left, const polyglue::Result<T, E>& right) {
        if (left.isSuccess() != right.isSuccess()) {
            return false;
        }

        if (!left.isSuccess()) {
            return left.error() == right.error();
        }

        if constexpr (std::is_void_v<T>) {
            return true;
        } else {
            return left.value() == right.value();
        }
    }
};

}  // namespace conformance::pairs

#endif
