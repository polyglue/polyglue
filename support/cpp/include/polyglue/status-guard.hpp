#ifndef POLYGLUE_STATUS_GUARD_HPP
#define POLYGLUE_STATUS_GUARD_HPP

#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <type_traits>
#include <utility>

namespace polyglue {

// Runs C++ code at a boundary that reports a status instead of throwing, such as an exported function another language calls. A failed PolyGlue call keeps its status, an action may return its own status, and any other exception becomes an internal error.
class StatusGuard {
   public:
    template <typename Action>
    static Status run(Action&& action) noexcept {
        try {
            if constexpr (std::is_same_v<std::invoke_result_t<Action>, Status>) {
                return std::forward<Action>(action)();
            } else {
                std::forward<Action>(action)();
                return Status::Ok;
            }
        } catch (const RuntimeError& error) {
            return error.status();
        } catch (...) {
            return Status::InternalError;
        }
    }
};

}  // namespace polyglue

#endif
