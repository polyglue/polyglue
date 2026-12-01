#ifndef POLYGLUE_SERVICE_TRAITS_HPP
#define POLYGLUE_SERVICE_TRAITS_HPP

namespace polyglue::detail {

// The generator specializes this template for every interface, so the registry is typed by the interface alone.
template <typename Interface>
struct ServiceTraits;

}  // namespace polyglue::detail

#endif
