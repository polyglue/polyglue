#pragma once

namespace polyglue {

// Each generated callback lends an Objective-C block to a call as a provider owner and wraps the owners native code passes as blocks, through the specialization for its table type.
template <typename Table>
struct ObjcCallback;

}  // namespace polyglue
