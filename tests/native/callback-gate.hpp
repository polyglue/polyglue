#pragma once

#include <semaphore>

namespace polyglue::test {

class CallbackGate {
   public:
    void hold_callback() {
        entered.release();
        resume.acquire();
    }

    void wait_until_entered() { entered.acquire(); }

    void allow_return() { resume.release(); }

   private:
    std::binary_semaphore entered{0};
    std::binary_semaphore resume{0};
};

}  // namespace polyglue::test
