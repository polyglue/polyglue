#ifndef POLYGLUE_PYTHON_CONTEXT_HPP
#define POLYGLUE_PYTHON_CONTEXT_HPP

#include <Python.h>

#include <list>
#include <polyglue/data-loan.hpp>
#include <polyglue/limits.hpp>

namespace polyglue::python {

// What the values of one call share: the sizes counted so far, the event loop of the implementation that answers and the views lent to it.
struct Context {
    detail::Limits limits;
    PyObject* loop = nullptr;
    std::list<detail::DataLoan> loans;
};

}  // namespace polyglue::python

#endif
