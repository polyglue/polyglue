#ifndef POLYGLUE_DART_JOB_LIST_HPP
#define POLYGLUE_DART_JOB_LIST_HPP

#include <polyglue/dart-job.hpp>

namespace polyglue::dart {

// Keeps jobs in the order they arrived through the links the jobs carry, so adding one never allocates. A job belongs to one list at a time, and the attachment that owns the lists guards them.
class JobList {
   public:
    Job* first() const noexcept {
        return storedFirst;
    }

    void add(Job* job) noexcept {
        job->link(storedLast, nullptr);

        if (storedLast == nullptr) {
            storedFirst = job;
        } else {
            storedLast->link(storedLast->previous(), job);
        }

        storedLast = job;
    }

    void remove(Job* job) noexcept {
        auto* previous = job->previous();
        auto* next = job->next();

        if (previous == nullptr) {
            storedFirst = next;
        } else {
            previous->link(previous->previous(), next);
        }

        if (next == nullptr) {
            storedLast = previous;
        } else {
            next->link(previous, next->next());
        }

        job->link(nullptr, nullptr);
    }

   private:
    Job* storedFirst = nullptr;
    Job* storedLast = nullptr;
};

}  // namespace polyglue::dart

#endif
