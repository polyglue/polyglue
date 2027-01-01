#ifndef POLYGLUE_RESULT_HPP
#define POLYGLUE_RESULT_HPP

#include <type_traits>
#include <utility>
#include <variant>

namespace polyglue {

template <typename T, typename E>
class Result {
   public:
    using Success = std::conditional_t<std::is_void_v<T>, std::monostate, T>;

    [[nodiscard]] static Result success(Success value)
        requires (!std::is_void_v<T>)
    {
        return Result(std::in_place_index<0>, std::move(value));
    }

    [[nodiscard]] static Result success()
        requires std::is_void_v<T>
    {
        return Result(std::in_place_index<0>);
    }

    [[nodiscard]] static Result failure(E error) {
        return Result(std::in_place_index<1>, std::move(error));
    }

    [[nodiscard]] bool isSuccess() const noexcept {
        return payload.index() == 0;
    }

    [[nodiscard]] const Success& value() const &
        requires (!std::is_void_v<T>)
    {
        return std::get<0>(payload);
    }

    [[nodiscard]] const E& error() const & {
        return std::get<1>(payload);
    }

    friend bool operator==(const Result&, const Result&) = default;

   private:
    template <std::size_t Index, typename... Args>
    explicit Result(std::in_place_index_t<Index> index, Args&&... args) : payload(index, std::forward<Args>(args)...) {}

    std::variant<Success, E> payload;
};

}  // namespace polyglue

#endif
