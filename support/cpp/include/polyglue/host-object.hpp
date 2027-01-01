#ifndef POLYGLUE_HOST_OBJECT_HPP
#define POLYGLUE_HOST_OBJECT_HPP

namespace polyglue::detail {

// Marks an implementation that stands for an object of another language, so C++ reaches it through the runtime and the rules of that language.
class HostObject {
   public:
    virtual ~HostObject() = default;
};

}  // namespace polyglue::detail

#endif
