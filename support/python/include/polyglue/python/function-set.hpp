#ifndef POLYGLUE_PYTHON_FUNCTION_SET_HPP
#define POLYGLUE_PYTHON_FUNCTION_SET_HPP

#include <polyglue/python/method-entry.hpp>
#include <span>
#include <string_view>
#include <vector>

namespace polyglue::python {

// The static operations of one interface, which are functions of their module.
class FunctionSet {
   public:
    FunctionSet(std::string_view module, std::span<MethodEntry> functions) : storedModule(module), storedFunctions(functions) { sets().push_back(this); }

    FunctionSet(const FunctionSet&) = delete;
    FunctionSet& operator=(const FunctionSet&) = delete;

    static const std::vector<const FunctionSet*>& all() { return sets(); }

    std::string_view module() const noexcept { return storedModule; }
    std::span<MethodEntry> functions() const noexcept { return storedFunctions; }

   private:
    static std::vector<const FunctionSet*>& sets() {
        static std::vector<const FunctionSet*> stored;
        return stored;
    }

    std::string_view storedModule;
    std::span<MethodEntry> storedFunctions;
};

}  // namespace polyglue::python

#endif
