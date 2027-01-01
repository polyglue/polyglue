#ifndef POLYGLUE_C_SHAPE_HPP
#define POLYGLUE_C_SHAPE_HPP

namespace polyglue::c {

// What a C value needs when it leaves a call: nothing, a ticket of its own, or an owner of the memory it borrows from.
enum class Shape {
    plain,
    ticket,
    borrowed,
};

}  // namespace polyglue::c

#endif
