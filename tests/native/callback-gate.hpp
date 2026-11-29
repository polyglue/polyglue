#pragma once

#include <semaphore>

namespace polyglue::test {

class CallbackGate {
   public:
    void hold_callback() {
        entered_.release();
        resume_.acquire();
    }

    void wait_until_entered() { entered_.acquire(); }

    void allow_return() { resume_.release(); }

   private:
    std::binary_semaphore entered_{0};
    std::binary_semaphore resume_{0};
};

}  // namespace polyglue::test
