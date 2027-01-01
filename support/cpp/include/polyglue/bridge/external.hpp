#ifndef POLYGLUE_BRIDGE_EXTERNAL_HPP
#define POLYGLUE_BRIDGE_EXTERNAL_HPP

#include <new>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <utility>

namespace polyglue::bridge {

// The adapter of an app between its own type and the representation that crosses the languages. A failure of the adapter becomes a conversion failure.
template <typename T, typename Representation, auto ToRepresentation, auto FromRepresentation>
class Adapter {
   public:
    using Value = Representation;

    static Representation write(const T& value) {
        return guard([&]() -> Representation { return ToRepresentation(value); });
    }

    static T read(Representation value) {
        return guard([&]() -> T { return FromRepresentation(std::move(value)); });
    }

   private:
    template <typename Conversion>
    static auto guard(Conversion conversion) {
        try {
            return conversion();
        } catch (const RuntimeError&) {
            throw;
        } catch (const std::bad_alloc&) {
            throw;
        } catch (...) {
            throw RuntimeError(Status::ConversionFailed);
        }
    }
};

// What the bridge knows of one external type of the app. Generated code specializes it with its adapter.
template <typename T>
struct External;

}  // namespace polyglue::bridge

#endif
