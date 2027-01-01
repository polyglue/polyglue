#ifndef APP_TASKS_CPP_STAMP_HPP
#define APP_TASKS_CPP_STAMP_HPP

#include <string>
#include <tasks/Stamp.hpp>
#include <utility>

namespace app::tasks {

// A C++ stamp with a fixed mark, which callbacks receive and return.
class CppStamp final : public Stamp {
   public:
    explicit CppStamp(std::string mark) : storedMark(std::move(mark)) {}

    std::string mark() override { return storedMark; }

   private:
    std::string storedMark;
};

}  // namespace app::tasks

#endif
