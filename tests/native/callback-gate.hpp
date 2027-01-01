#pragma once

#include <semaphore>

namespace polyglue::test {

class CallbackGate {
   public:
    void holdCallback() {
        entered.release();
        resume.acquire();
    }

    void waitUntilEntered() { entered.acquire(); }

    void allowReturn() { resume.release(); }

   private:
    std::binary_semaphore entered{0};
    std::binary_semaphore resume{0};
};

}  // namespace polyglue::test
