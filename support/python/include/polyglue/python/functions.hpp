#ifndef POLYGLUE_PYTHON_FUNCTIONS_HPP
#define POLYGLUE_PYTHON_FUNCTIONS_HPP

#include <array>
#include <polyglue/python/function-set.hpp>
#include <polyglue/python/method-entry.hpp>
#include <polyglue/python/method.hpp>
#include <string_view>

namespace polyglue::python {

// Links the static operations of one interface into the app binary.
template <typename... Methods>
class Functions {
   public:
    explicit Functions(std::string_view module) : storedSet(module, entries) {}

   private:
    static inline std::array<MethodEntry, sizeof...(Methods)> entries{Methods::entry()...};
    FunctionSet storedSet;
};

}  // namespace polyglue::python

#endif
