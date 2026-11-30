#ifndef POLYGLUE_DEFAULT_CONTEXT_HPP
#define POLYGLUE_DEFAULT_CONTEXT_HPP

#include <polyglue/registry.h>

#include <exception>
#include <polyglue/runtime-error.hpp>
#include <utility>

namespace polyglue {

// Selecting a context or attachment as the default makes ServiceRegistry::global() use its default registry until the selection is destroyed.
class DefaultContext {
   public:
    static DefaultContext select(polyglue_token scope) {
        polyglue_token selection{};
        const auto status = polyglue_context_select_default(scope, &selection);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }

        return DefaultContext(selection);
    }

    ~DefaultContext() { clear(); }

    DefaultContext(DefaultContext&& other) noexcept : stored_selection(std::exchange(other.stored_selection, polyglue_token{})) {}

    DefaultContext& operator=(DefaultContext&& other) noexcept {
        if (this != &other) {
            clear();
            stored_selection = std::exchange(other.stored_selection, polyglue_token{});
        }

        return *this;
    }

    DefaultContext(const DefaultContext&) = delete;
    DefaultContext& operator=(const DefaultContext&) = delete;

   private:
    explicit DefaultContext(polyglue_token selection) noexcept : stored_selection(selection) {}

    // Closing the selected context or attachment already cleared the selection, which leaves this control stale.
    void clear() noexcept {
        if (polyglue_provider_is_empty(stored_selection)) {
            return;
        }

        const auto status = polyglue_context_clear_default(stored_selection);

        if (status != POLYGLUE_OK && status != POLYGLUE_STALE_HANDLE) {
            std::terminate();
        }

        stored_selection = {};
    }

    polyglue_token stored_selection;
};

}  // namespace polyglue

#endif
