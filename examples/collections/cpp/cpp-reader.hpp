#ifndef COLLECTIONS_CPP_READER_HPP
#define COLLECTIONS_CPP_READER_HPP

#include <collections/Reader.hpp>

#include <string>
#include <utility>

namespace app::collections {

class CppReader final : public Reader {
   public:
    explicit CppReader(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

   private:
    std::string storedName;
};

}  // namespace app::collections

#endif
