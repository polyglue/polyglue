#ifndef POLYGLUE_PYTHON_TYPE_LIST_HPP
#define POLYGLUE_PYTHON_TYPE_LIST_HPP

namespace polyglue::python {

// The types of the members of a record or of the cases of a variant.
template <typename... Items>
struct TypeList {};

}  // namespace polyglue::python

#endif
