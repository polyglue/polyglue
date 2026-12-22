#ifndef POLYGLUE_EXTERNAL_CONVERSION_HPP
#define POLYGLUE_EXTERNAL_CONVERSION_HPP

#include <new>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <utility>

namespace polyglue::detail {

// Runs one direction of a user adapter for an external type. A PolyGlue failure keeps its status, an exhausted allocation stays a resource failure, and any other exception the adapter throws becomes a conversion failure, so a caller never sees a default value or the adapter's own exception type.
class ExternalConversion {
   public:
    template <typename Convert>
    static auto run(Convert&& convert) {
        try {
            return std::forward<Convert>(convert)();
        } catch (const RuntimeError&) {
            throw;
        } catch (const std::bad_alloc&) {
            throw RuntimeError(Status::ResourceExhausted);
        } catch (...) {
            throw RuntimeError(Status::ConversionFailed);
        }
    }
};

}  // namespace polyglue::detail

#endif
