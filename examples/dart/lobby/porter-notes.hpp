#pragma once

#include <exception>
#include <lobby/Porter.hpp>
#include <memory>
#include <string>
#include <utility>

namespace lobby {

// Hands notes to the Dart porter from places where no exception may leave, and keeps the first failure for the check. Only the isolate thread uses it.
class PorterNotes {
   public:
    explicit PorterNotes(std::shared_ptr<Porter> porter) : porter(std::move(porter)) {}

    void add(const std::string& entry) const noexcept {
        try {
            porter->note(entry);
        } catch (const std::exception& error) {
            if (failure.empty()) {
                failure = entry + ": " + error.what();
            }
        }
    }

    static const std::string& trouble() noexcept {
        return failure;
    }

   private:
    std::shared_ptr<Porter> porter;
    inline static std::string failure;
};

}  // namespace lobby
