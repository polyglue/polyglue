#ifndef POLYGLUE_C_ANSWER_HPP
#define POLYGLUE_C_ANSWER_HPP

#include <polyglue/abi.h>

#include <polyglue/c/convert.hpp>
#include <polyglue/c/shape.hpp>
#include <polyglue/c/value-type.hpp>
#include <utility>

namespace polyglue::c {

// The outputs of a C function: its result, the owner of the memory the result borrows from and the error details.
template <typename T, Shape Kind = Convert<T>::shape>
struct Answer {
    View<T>* result;
    polyglue_error_details** details;

    // The outputs are checked before the call, so a wrong one never runs the implementation.
    void require() const {
        Check::require(result != nullptr);

        if constexpr (Kind == Shape::ticket) {
            Check::empty(result);
        }
    }

    void write(T value) const { ValueType<T>::answer(std::move(value), result, nullptr); }
};

template <typename T>
struct Answer<T, Shape::borrowed> {
    View<T>* result;
    polyglue_token* owner;
    polyglue_error_details** details;

    void require() const {
        Check::require(result != nullptr);
        Check::empty(owner);
    }

    void write(T value) const { ValueType<T>::answer(std::move(value), result, owner); }
};

template <>
struct Answer<void, Shape::plain> {
    polyglue_error_details** details;

    void require() const noexcept {}
};

// The outputs of a C function that starts an async call.
struct Started {
    polyglue_token* operation;
    polyglue_error_details** details;
};

}  // namespace polyglue::c

#endif
